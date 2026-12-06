#include "RemoteMenu.h"

#include "BoardPins.h"
#include "devices/DeviceSearch.h"
#include "display/Display.h"
#include "system/Log.h"

// il font del display (6x8 px a dimensione 1) non ha le lettere accentate
static const int16_t CHAR_W = 6;

enum class MENU_ITEM
{
  INFO, // per prima: all'apertura e' selezionata una voce che mostra soltanto (un SW di troppo non riavvia)
  CONNECTION,
  FILE_REMOTE,
  SEARCH_ESP32,
  DEVICES,
  EXIT,
  COUNT
};

struct MenuItemText
{
  const char *line1;
  const char *line2; // "" = una sola riga
  const char *description;
};

static const MenuItemText ITEMS[] = {
    {"INFO", "", "stato e rete"},
    {"CONNESSIONE", "", ""}, // descrizione calcolata: drawConnectionItem()
    {"FILE", "REMOTE", "microSD in rete"},
    {"RICERCA", "ESP32", "aggiorna la lista"},
    {"DISPOSITIVI", "ESP32", "stato dispositivi"},
    {"ESCI", "", "chiude il menu"},
};
static const int ITEM_COUNT = (int)MENU_ITEM::COUNT;

enum class MENU_SCREEN
{
  LIST,        // elenco delle voci
  FILE_REMOTE, // riavvio in modalita' SD in corso
  CONNECTION,  // modalita' di connessione cambiata, riavvio in corso
  SEARCH,      // ricerca ESP32: avanzamento e risultato
  INFO,        // pagine di informazioni (voci DISPOSITIVI ESP32 e INFO)
  DEVICE_TOGGLE, // conferma per abilitare / disabilitare un dispositivo
  ERROR_MESSAGE, // messaggio di errore per ERROR_MS, poi torna all'elenco
  DEVICE_TEST    // prova del collegamento avviata dall'app
};

static const uint32_t SEARCH_REFRESH_MS = 250;
static const uint32_t ERROR_MS = 2000;
static const uint32_t INFO_REFRESH_MS = 1000;
// SW tenuto premuto nella lista dei dispositivi: barra da HOLD_SHOW_MS, conferma a HOLD_MS
static const uint32_t HOLD_SHOW_MS = 300;
static const uint32_t HOLD_MS = 1200;
static const uint32_t HOLD_REFRESH_MS = 50;
static const uint32_t RELEASE_MIN_MS = 200; // prima di questo tempo un rilascio puo' essere un rimbalzo
static const uint32_t APP_SEARCH_RESULT_MS = 5000; // ricerca dall'app finita senza modifiche: esito a schermo

static RemoteMenuCallbacks callbacks;
static bool active = false;
static MENU_SCREEN screen = MENU_SCREEN::LIST;
static int selected = 0;
static int infoPage = 0;
// pagine mostrate dalla schermata INFO: callbacks.infoPages o callbacks.devicePages
static std::vector<MenuInfoPage> (*pagesProvider)() = nullptr;
static const char *pagesEmptyTitle = "INFO";
static const char *pagesEmptyText = "nessuna info";
static uint32_t screenUntilMs = 0; // fine della schermata di errore
static uint32_t lastDrawMs = 0;
static SEARCH_PHASE shownPhase = SEARCH_PHASE::IDLE;
static bool dirty = true;
static String errorText = "";
static bool swArmed = false; // SW premuto in una pagina con holdAction: si decide al rilascio o a HOLD_MS
static uint32_t swArmedMs = 0;
static uint32_t heldNowMs = 0;
static String toggleName = "", toggleAction = "";
static int lastHorizontal = 0;     // -1 sinistra, +1 destra, 0 nessuna: si scorre solo sul fronte
static bool searchFromApp = false; // schermata della ricerca aperta dall'app (remoteMenuShowSearch)
static uint32_t searchEndedMs = 0; // quando la ricerca dall'app e' finita (0 = non ancora)
static uint32_t testEndedMs = 0;   // quando la prova del collegamento e' finita (0 = non ancora)
static bool testShownRunning = false;
static const uint32_t TEST_REFRESH_MS = 300; // animazione dei puntini durante la prova

void remoteMenuBegin(const RemoteMenuCallbacks &cb)
{
  callbacks = cb;
}

bool remoteMenuActive()
{
  return active;
}

static void showScreen(MENU_SCREEN s)
{
  screen = s;
  dirty = true;
}

void remoteMenuOpen()
{
  active = true;
  selected = 0;
  infoPage = 0;
  lastHorizontal = 0;
  swArmed = false;
  searchFromApp = false;
  showScreen(MENU_SCREEN::LIST);
  displaySetOn(true); // il menu si vede anche se lo schermo era spento
  logInfo("[Menu] aperto");
}

void remoteMenuShowSearch()
{
  if (!active)
    remoteMenuOpen();
  searchFromApp = true;
  searchEndedMs = 0;
  swArmed = false;
  shownPhase = SEARCH_PHASE::IDLE;
  showScreen(MENU_SCREEN::SEARCH);
  displaySetOn(true);
  logInfo("[Menu] ricerca avviata dall'app");
}

void remoteMenuShowDeviceTest()
{
  if (!active)
    remoteMenuOpen();
  else if (screen == MENU_SCREEN::SEARCH)
    deviceSearchCancel(); // non succede (l'API rifiuta la prova durante la ricerca), ma la schermata la lascerebbe orfana
  testEndedMs = 0;
  testShownRunning = true;
  swArmed = false;
  showScreen(MENU_SCREEN::DEVICE_TEST);
  displaySetOn(true);
}

void remoteMenuClose()
{
  if (!active)
    return;
  active = false;
  if (screen == MENU_SCREEN::SEARCH)
    deviceSearchCancel();
  logInfo("[Menu] chiuso");
}

// -1 se la direzione va a sinistra, +1 a destra, 0 altrimenti (anche nelle varianti diagonali e *_BUTTON)
static int horizontalOf(J_DIRECTION direction)
{
  switch (direction)
  {
  case J_DIRECTION::LEFT:
  case J_DIRECTION::UP_LEFT:
  case J_DIRECTION::DOWN_LEFT:
  case J_DIRECTION::LEFT_BUTTON:
  case J_DIRECTION::UP_LEFT_BUTTON:
  case J_DIRECTION::DOWN_LEFT_BUTTON:
    return -1;
  case J_DIRECTION::RIGHT:
  case J_DIRECTION::UP_RIGHT:
  case J_DIRECTION::DOWN_RIGHT:
  case J_DIRECTION::RIGHT_BUTTON:
  case J_DIRECTION::UP_RIGHT_BUTTON:
  case J_DIRECTION::DOWN_RIGHT_BUTTON:
    return 1;
  default:
    return 0;
  }
}

// Dimensione del carattere piu' grande (fino a maxSize) con cui text entra in maxWidth
static uint8_t fitSize(const String &text, int16_t maxWidth, uint8_t maxSize)
{
  uint8_t size = maxSize;
  while (size > 1 && (int16_t)text.length() * CHAR_W * size > maxWidth)
    size--;
  return size;
}

// ---------------------------------------------------------------------------
// Disegno
// ---------------------------------------------------------------------------

static const char *transportName(bool espNow)
{
  return espNow ? "ESP-NOW" : "API-CALL";
}

static bool usesEspNow()
{
  return callbacks.usesEspNow != nullptr && callbacks.usesEspNow();
}

// Voce CONNESSIONE: "cambia modalita' da X a Y" a dimensione 2, su quattro righe
static void drawConnectionItem(int16_t boxY)
{
  bool espNow = usesEspNow();
  displayPrintCentered(ITEMS[(int)MENU_ITEM::CONNECTION].line1, boxY + 10, 2, RGB565_WHITE);
  displayPrintCentered("cambia", boxY + 40, 2, RGB565_YELLOW);
  displayPrintCentered("modalita' da", boxY + 62, 2, RGB565_YELLOW);
  displayPrintCentered(transportName(espNow), boxY + 84, 2, RGB565_YELLOW);
  displayPrintCentered(String("a ") + transportName(!espNow), boxY + 106, 2, RGB565_YELLOW);
}

static void drawItem(int16_t boxY, int16_t innerW);

static void drawList()
{
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("MENU", 8, 3, RGB565_CYAN);

  // riquadro della voce selezionata, con le frecce ai lati
  const int16_t boxX = 26, boxY = 44, boxW = LCD_WIDTH - 52, boxH = 130;
  gfx->drawRoundRect(boxX, boxY, boxW, boxH, 10, RGB565_CYAN);
  gfx->setTextSize(3);
  gfx->setTextColor(RGB565_LIGHTGREY);
  gfx->setCursor(4, boxY + boxH / 2 - 12);
  gfx->print("<");
  gfx->setCursor(LCD_WIDTH - 4 - 3 * CHAR_W, boxY + boxH / 2 - 12);
  gfx->print(">");

  const int16_t innerW = boxW - 8;
  if ((MENU_ITEM)selected == MENU_ITEM::CONNECTION)
    drawConnectionItem(boxY);
  else
    drawItem(boxY, innerW);

  // pallini: posizione nell'elenco
  const int16_t dotY = 190, dotR = 5, dotGap = 22;
  int16_t dotX = LCD_WIDTH / 2 - (ITEM_COUNT - 1) * dotGap / 2;
  for (int i = 0; i < ITEM_COUNT; i++, dotX += dotGap)
  {
    if (i == selected)
      gfx->fillCircle(dotX, dotY, dotR, RGB565_CYAN);
    else
      gfx->drawCircle(dotX, dotY, dotR, RGB565_DARKGREY);
  }

  displayPrintCentered("SW conferma", 208, 1, RGB565_LIGHTGREY);
  displayPrintCentered("BOOT + SW esci", 222, 1, RGB565_LIGHTGREY);
  displayFlush();
}

// Voce normale: titolo su una o due righe e descrizione in giallo
static void drawItem(int16_t boxY, int16_t innerW)
{
  const MenuItemText &item = ITEMS[selected];
  String line1 = item.line1;
  String line2 = item.line2;
  if (line2.length() == 0)
  {
    displayPrintCentered(line1, boxY + 36, fitSize(line1, innerW, 4), RGB565_WHITE);
  }
  else
  {
    uint8_t size = min(fitSize(line1, innerW, 3), fitSize(line2, innerW, 3));
    displayPrintCentered(line1, boxY + 22, size, RGB565_WHITE);
    displayPrintCentered(line2, boxY + 54, size, RGB565_WHITE);
  }
  String description = item.description;
  int space = description.lastIndexOf(' ');
  if ((int16_t)description.length() * CHAR_W * 2 <= innerW || space < 0)
  {
    displayPrintCentered(description, boxY + 98, fitSize(description, innerW, 2), RGB565_YELLOW);
  }
  else // non entra a dimensione 2: due righe
  {
    displayPrintCentered(description.substring(0, space), boxY + 86, 2, RGB565_YELLOW);
    displayPrintCentered(description.substring(space + 1), boxY + 106, 2, RGB565_YELLOW);
  }
}

static void drawConnectionChange()
{
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("CONNESSIONE", 40, 3, RGB565_CYAN);
  displayPrintCentered("Passo a", 100, 2, RGB565_WHITE);
  displayPrintCentered(transportName(!usesEspNow()), 126, 3, RGB565_YELLOW);
  displayPrintCentered("Riavvio...", 180, 2, RGB565_WHITE);
  displayFlush();
}

static void drawFileRemote()
{
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("FILE REMOTE", 40, 3, RGB565_CYAN);
  displayPrintCentered("Riavvio in", 100, 2, RGB565_WHITE);
  displayPrintCentered("modalita' SD", 124, 2, RGB565_WHITE);
  displayPrintCentered("microSD come unita' di rete", 170, 1, RGB565_LIGHTGREY);
  displayPrintCentered("(WebDAV)", 184, 1, RGB565_LIGHTGREY);
  displayFlush();
}

static void drawSearch()
{
  const DeviceSearchStatus &st = deviceSearchStatus();
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("RICERCA ESP32", 10, 2, RGB565_CYAN);
  gfx->drawFastHLine(0, 34, LCD_WIDTH, RGB565_DARKGREY);

  switch (st.phase)
  {
  case SEARCH_PHASE::DONE:
    displayPrintCentered("Trovati: " + String(st.found), 48, 2, RGB565_WHITE);
    displayPrintCentered("Aggiornati: " + String(st.updated), 76, 2, st.updated > 0 ? RGB565_GREEN : RGB565_WHITE);
    displayPrintCentered("Nuovi: " + String(st.added), 104, 2, st.added > 0 ? RGB565_GREEN : RGB565_WHITE);
    displayPrintCentered("Non trovati: " + String(st.missing), 132, 2, st.missing > 0 ? RGB565_ORANGE : RGB565_WHITE);
    if (st.discarded > 0)
      displayPrintCentered("Lista piena: " + String(st.discarded), 160, 2, RGB565_RED);
    displayPrintCentered(st.saved ? "Salvato: riavvio..." : "Nessuna modifica", 188, 2, RGB565_YELLOW);
    displayPrintCentered(st.saved ? "SW riavvia subito" : "SW indietro", 224, 1, RGB565_LIGHTGREY);
    break;

  case SEARCH_PHASE::FAILED:
    displayPrintCentered("ERRORE", 70, 3, RGB565_RED);
    displayPrintCentered(st.error, 120, fitSize(st.error, LCD_WIDTH - 10, 2), RGB565_WHITE);
    displayPrintCentered("SW indietro", 224, 1, RGB565_LIGHTGREY);
    break;

  default:
  {
    String text = st.phase == SEARCH_PHASE::SCANNING   ? "Scansione rete"
                  : st.phase == SEARCH_PHASE::CHECKING ? "Verifica"
                                                       : "Attendere...";
    displayPrintCentered(text, 62, 2, RGB565_WHITE);
    const int16_t barX = 10, barY = 100, barW = LCD_WIDTH - 20, barH = 16;
    gfx->drawRect(barX, barY, barW, barH, RGB565_YELLOW);
    if (st.total > 0)
      gfx->fillRect(barX + 2, barY + 2, (int32_t)(barW - 4) * min(st.progress, st.total) / st.total, barH - 4,
                    RGB565_YELLOW);
    displayPrintCentered(String(st.progress) + "/" + String(st.total), 132, 2, RGB565_LIGHTGREY);
    displayPrintCentered("Trovati: " + String(st.found), 170, 2, RGB565_GREEN);
    displayPrintCentered("SW annulla", 224, 1, RGB565_LIGHTGREY);
    break;
  }
  }
  displayFlush();
}

// Testo su piu' righe (a capo agli spazi) centrate da y: dimensione 2 se entra in maxLines, altrimenti 1
static void printWrapped(const String &text, int16_t y, int maxLines, uint16_t color)
{
  for (uint8_t size = 2; size >= 1; size--)
  {
    const int maxChars = (LCD_WIDTH - 8) / (CHAR_W * size);
    std::vector<String> lines;
    String rest = text;
    rest.trim();
    while (rest.length() > 0)
    {
      int cut = rest.length();
      if (cut > maxChars)
      {
        cut = rest.lastIndexOf(' ', maxChars);
        if (cut <= 0)
          cut = maxChars;
      }
      String line = rest.substring(0, cut);
      line.trim();
      lines.push_back(line);
      rest = rest.substring(cut);
      rest.trim();
    }
    if ((int)lines.size() <= maxLines || size == 1)
    {
      for (size_t i = 0; i < lines.size() && (int)i < maxLines * (3 - size); i++)
        displayPrintCentered(lines[i], y + i * (size * 8 + 4), size, color);
      return;
    }
  }
}

static void drawDeviceTest()
{
  MenuDeviceTest test;
  if (callbacks.deviceTest != nullptr)
    callbacks.deviceTest(test);
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("PROVA", 4, 2, RGB565_CYAN);
  displayPrintCentered("COLLEGAMENTO", 24, 2, RGB565_CYAN);
  gfx->drawFastHLine(0, 46, LCD_WIDTH, RGB565_DARKGREY);

  // pallino + nome
  String name = test.deviceName;
  uint8_t size = fitSize(name, LCD_WIDTH - 40, 2);
  int16_t textW = name.length() * CHAR_W * size;
  int16_t startX = (LCD_WIDTH - textW - 22) / 2;
  gfx->fillCircle(startX + 8, 62, 8, test.color);
  gfx->drawCircle(startX + 8, 62, 8, RGB565_WHITE);
  gfx->setTextSize(size);
  gfx->setTextColor(RGB565_WHITE);
  gfx->setCursor(startX + 22, 62 - size * 4);
  gfx->print(name);

  displayPrintCentered(test.ip + "  " + test.mode, 80, 1, RGB565_LIGHTGREY);
  displayPrintCentered(test.macAdress, 94, 1, RGB565_LIGHTGREY);

  if (test.running)
  {
    String dots = "";
    for (uint32_t i = 0; i < (millis() / TEST_REFRESH_MS) % 4; i++)
      dots += ".";
    displayPrintCentered("Prova in corso", 130, 2, RGB565_YELLOW);
    displayPrintCentered(dots, 154, 2, RGB565_YELLOW);
  }
  else
  {
    displayPrintCentered(test.ok ? "RIUSCITO" : "NON RIUSCITO", 116, 3, test.ok ? RGB565_GREEN : RGB565_RED);
    printWrapped(test.message, 150, 3, RGB565_WHITE);
  }
  displayPrintCentered("SW indietro", 224, 1, RGB565_LIGHTGREY);
  displayFlush();
}

static void drawError()
{
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("ERRORE", 70, 3, RGB565_RED);
  displayPrintCentered(errorText, 120, fitSize(errorText, LCD_WIDTH - 10, 2), RGB565_WHITE);
  displayFlush();
}

// Larghezza utile del titolo delle pagine di informazioni
static const int16_t TITLE_W = LCD_WIDTH - 8;

// Titolo su una riga se entra a dimensione 2, altrimenti su due righe spezzate al separatore
// (spazio, '_', '-') piu' vicino al centro; senza separatori utili si taglia a meta'.
static std::vector<String> splitTitle(const String &title)
{
  const int maxChars = TITLE_W / (CHAR_W * 2);
  if ((int)title.length() <= maxChars)
    return {title};
  int best = -1;
  for (int i = 1; i < (int)title.length() - 1; i++)
  {
    char c = title[i];
    if (c != ' ' && c != '_' && c != '-')
      continue;
    int first = c == ' ' ? i : i + 1; // lo spazio si toglie, '_' e '-' restano a fine riga
    if (best < 0 || abs(first - (int)title.length() / 2) < abs(best - (int)title.length() / 2))
      best = first;
  }
  if (best < 0)
    best = (title.length() + 1) / 2;
  String line1 = title.substring(0, best);
  String line2 = title.substring(best);
  line1.trim();
  line2.trim();
  return {line1, line2};
}

// Pagina di informazioni: titolo (anche su due righe), poi fino a 6 righe "etichetta piccola + valore grande"
static void drawInfo()
{
  std::vector<MenuInfoPage> pages;
  if (pagesProvider != nullptr)
    pages = pagesProvider();
  if (pages.empty())
    pages.push_back({pagesEmptyTitle, {{"", pagesEmptyText}}});
  if (infoPage >= (int)pages.size())
    infoPage = 0;
  const MenuInfoPage &page = pages[infoPage];

  gfx->fillScreen(RGB565_BLACK);
  // titolo a tutta larghezza; se non entra su una riga va su due (in fondo le frecce e la pagina)
  std::vector<String> titleLines = splitTitle(page.title);
  int16_t y;
  int16_t rowH;
  if (titleLines.size() == 1)
  {
    displayPrintCentered(titleLines[0], 6, fitSize(titleLines[0], TITLE_W, 2), RGB565_CYAN);
    gfx->drawFastHLine(0, 26, LCD_WIDTH, RGB565_DARKGREY);
    y = 31;
    rowH = 32;
  }
  else
  {
    uint8_t size = min(fitSize(titleLines[0], TITLE_W, 2), fitSize(titleLines[1], TITLE_W, 2));
    displayPrintCentered(titleLines[0], 3, size, RGB565_CYAN);
    displayPrintCentered(titleLines[1], 21, size, RGB565_CYAN);
    gfx->drawFastHLine(0, 39, LCD_WIDTH, RGB565_DARKGREY);
    y = 43;
    rowH = 30;
  }

  const int16_t rowX = 8, rowW = LCD_WIDTH - 16;
  for (size_t i = 0; i < page.rows.size() && i < 6; i++, y += rowH)
  {
    const MenuInfoRow &row = page.rows[i];
    gfx->setTextSize(1);
    gfx->setTextColor(RGB565_DARKGREY);
    gfx->setCursor(rowX, y);
    gfx->print(row.label);

    // valore vuoto: "-", oppure solo il pallino se la riga ne ha uno
    String value = row.value.length() > 0 ? row.value : String(row.dotColor >= 0 ? "" : "-");
    uint8_t size = fitSize(value, rowW, 2);
    if ((int16_t)value.length() * CHAR_W * size > rowW) // troppo lungo anche a dimensione 1: tagliato
      value = value.substring(0, rowW / CHAR_W);
    int16_t valueY = y + 10 + (size == 1 ? 4 : 0);
    gfx->setTextSize(size);
    gfx->setTextColor(row.color);
    gfx->setCursor(rowX, valueY);
    gfx->print(value);
    if (row.dotColor >= 0) // pallino colorato dopo il valore (es. colore del dispositivo)
    {
      int16_t dotX = rowX + 7 + (value.length() > 0 ? (int16_t)value.length() * CHAR_W * size + 7 : 0);
      gfx->fillCircle(dotX, valueY + 4 * size - 1, 7, (uint16_t)row.dotColor);
      gfx->drawCircle(dotX, valueY + 4 * size - 1, 7, RGB565_DARKGREY);
    }
  }

  // SW tenuto premuto: barra che si riempie fino alla richiesta di conferma
  if (swArmed && heldNowMs >= HOLD_SHOW_MS)
  {
    const int16_t barX = 10, barY = 220, barW = LCD_WIDTH - 20, barH = 14;
    gfx->fillRect(0, 194, LCD_WIDTH, LCD_HEIGHT - 194, RGB565_BLACK);
    displayPrintCentered(page.holdAction, 198, 2, RGB565_YELLOW);
    gfx->drawRect(barX, barY, barW, barH, RGB565_YELLOW);
    uint32_t done = min(heldNowMs, HOLD_MS) - HOLD_SHOW_MS;
    gfx->fillRect(barX + 2, barY + 2, (int32_t)(barW - 4) * done / (HOLD_MS - HOLD_SHOW_MS), barH - 4, RGB565_YELLOW);
    displayFlush();
    return;
  }

  String footer = page.holdAction.length() > 0 ? "SW esci  tieni SW: " + page.holdAction : String("SW indietro");
  if (pages.size() > 1 && page.holdAction.length() > 0)
    footer = "< " + footer + " " + String(infoPage + 1) + "/" + String(pages.size()) + " >"; // fino a 39 caratteri
  else if (pages.size() > 1)
    footer = "<  " + footer + "   " + String(infoPage + 1) + "/" + String(pages.size()) + "  >";
  displayPrintCentered(footer, 228, 1, RGB565_LIGHTGREY);
  displayFlush();
}

static void drawDeviceToggle()
{
  gfx->fillScreen(RGB565_BLACK);
  std::vector<String> lines = splitTitle(toggleName);
  int16_t y = lines.size() == 1 ? 50 : 36;
  for (const String &line : lines)
  {
    displayPrintCentered(line, y, fitSize(line, TITLE_W, 2), RGB565_CYAN);
    y += 22;
  }
  displayPrintCentered(toggleAction + "?", 100, 3, RGB565_YELLOW);
  displayPrintCentered("SW conferma", 160, 2, RGB565_WHITE);
  displayPrintCentered("< > annulla", 190, 2, RGB565_LIGHTGREY);
  displayFlush();
}

// ---------------------------------------------------------------------------
// Logica
// ---------------------------------------------------------------------------

static void confirmSelected()
{
  switch ((MENU_ITEM)selected)
  {
  case MENU_ITEM::CONNECTION:
  {
    String error = "funzione non disponibile";
    if (callbacks.switchTransport != nullptr && callbacks.switchTransport(error))
    {
      showScreen(MENU_SCREEN::CONNECTION);
      break;
    }
    logWarning("[Menu] cambio modalita' non possibile: " + error);
    errorText = error;
    screenUntilMs = millis() + ERROR_MS;
    showScreen(MENU_SCREEN::ERROR_MESSAGE);
    break;
  }
  case MENU_ITEM::FILE_REMOTE:
  {
    String error = "funzione non disponibile";
    if (callbacks.requestFileRemote != nullptr && callbacks.requestFileRemote(error))
    {
      logInfo("[Menu] FILE REMOTE: riavvio in modalita' SD");
      showScreen(MENU_SCREEN::FILE_REMOTE);
    }
    else
    {
      logWarning("[Menu] FILE REMOTE non possibile: " + error);
      errorText = error;
      screenUntilMs = millis() + ERROR_MS;
      showScreen(MENU_SCREEN::ERROR_MESSAGE);
    }
    break;
  }
  case MENU_ITEM::SEARCH_ESP32:
  {
    String error = "funzione non disponibile";
    if (callbacks.startSearch != nullptr && callbacks.startSearch(error))
    {
      showScreen(MENU_SCREEN::SEARCH);
      break;
    }
    errorText = error;
    screenUntilMs = millis() + ERROR_MS;
    showScreen(MENU_SCREEN::ERROR_MESSAGE);
    break;
  }
  case MENU_ITEM::DEVICES:
    pagesProvider = callbacks.devicePages;
    pagesEmptyTitle = "DISPOSITIVI";
    pagesEmptyText = "nessun dispositivo";
    infoPage = 0;
    showScreen(MENU_SCREEN::INFO);
    break;
  case MENU_ITEM::INFO:
    pagesProvider = callbacks.infoPages;
    pagesEmptyTitle = "INFO";
    pagesEmptyText = "nessuna info";
    infoPage = 0;
    showScreen(MENU_SCREEN::INFO);
    break;
  case MENU_ITEM::EXIT:
    remoteMenuClose(); // main.cpp ridisegna la schermata normale e reinvia la direzione corrente
    break;
  default:
    break;
  }
}

// Schermata INFO con un'azione su SW tenuto premuto (lista dei dispositivi): rilascio = esce, HOLD_MS = conferma
static void updateHoldPage(const MenuInfoPage &page, bool confirmPressed, uint32_t now)
{
  if (confirmPressed)
  {
    swArmed = true;
    swArmedMs = now;
    return;
  }
  if (!swArmed)
    return;
  if (heldNowMs >= HOLD_MS)
  {
    swArmed = false;
    toggleName = page.title;
    toggleAction = page.holdAction;
    showScreen(MENU_SCREEN::DEVICE_TOGGLE);
  }
  else if (heldNowMs == 0 && now - swArmedMs >= RELEASE_MIN_MS)
  {
    swArmed = false;
    if (now - swArmedMs >= HOLD_SHOW_MS + RELEASE_MIN_MS)
      dirty = true; // barra gia' visibile e rilasciato prima della fine: ci si ripensa, si resta qui
    else
      showScreen(MENU_SCREEN::LIST);
  }
  else if (heldNowMs >= HOLD_SHOW_MS && now - lastDrawMs >= HOLD_REFRESH_MS)
    dirty = true;
}

void remoteMenuUpdate(J_DIRECTION direction, bool confirmPressed, uint32_t heldMs)
{
  heldNowMs = heldMs;
  if (!active)
    return;

  // scorrimento solo sul fronte: tenendo il joystick inclinato si avanza di una voce sola
  int horizontal = horizontalOf(direction);
  int step = horizontal != lastHorizontal ? horizontal : 0;
  lastHorizontal = horizontal;
  uint32_t now = millis();

  switch (screen)
  {
  case MENU_SCREEN::LIST:
    if (step != 0)
    {
      selected = (selected + step + ITEM_COUNT) % ITEM_COUNT;
      dirty = true;
    }
    if (confirmPressed)
      confirmSelected();
    break;

  case MENU_SCREEN::CONNECTION:
  case MENU_SCREEN::FILE_REMOTE:
    break; // il riavvio e' gia' programmato: si aspetta

  case MENU_SCREEN::SEARCH:
  {
    const DeviceSearchStatus &st = deviceSearchStatus();
    bool ended = st.phase == SEARCH_PHASE::DONE || st.phase == SEARCH_PHASE::FAILED || st.phase == SEARCH_PHASE::CANCELLED;
    if (confirmPressed)
    {
      if (st.phase == SEARCH_PHASE::DONE && st.saved)
      {
        if (callbacks.rebootNow != nullptr)
          callbacks.rebootNow();
      }
      else
      {
        deviceSearchCancel(); // senza effetto se e' gia' finita
        if (searchFromApp)
          remoteMenuClose(); // aperta dall'app: si torna alla schermata normale
        else
          showScreen(MENU_SCREEN::LIST);
      }
      break;
    }
    // aperta dall'app e finita senza modifiche: dopo qualche secondo si torna alla schermata normale
    if (searchFromApp && ended && !st.saved)
    {
      if (searchEndedMs == 0)
        searchEndedMs = now;
      else if (now - searchEndedMs >= APP_SEARCH_RESULT_MS)
      {
        remoteMenuClose();
        break;
      }
    }
    if (st.phase != shownPhase || now - lastDrawMs >= SEARCH_REFRESH_MS)
      dirty = true;
    shownPhase = st.phase;
    break;
  }

  case MENU_SCREEN::INFO:
    if (pagesProvider != nullptr && pagesProvider == callbacks.devicePages && (confirmPressed || swArmed))
    {
      std::vector<MenuInfoPage> pages = pagesProvider();
      if (infoPage < (int)pages.size())
      {
        updateHoldPage(pages[infoPage], confirmPressed, now);
        break; // con SW premuto non si cambia pagina
      }
    }
    if (confirmPressed)
    {
      showScreen(MENU_SCREEN::LIST);
      break;
    }
    if (step != 0)
    {
      size_t count = pagesProvider != nullptr ? pagesProvider().size() : 1;
      if (count > 1)
      {
        infoPage = (infoPage + step + (int)count) % (int)count;
        dirty = true;
      }
    }
    if (now - lastDrawMs >= INFO_REFRESH_MS)
      dirty = true; // valori aggiornati (RSSI, stato della rete)
    break;

  case MENU_SCREEN::DEVICE_TOGGLE:
    if (confirmPressed)
    {
      String error = "funzione non disponibile";
      if (callbacks.toggleDevice != nullptr && callbacks.toggleDevice(infoPage, error))
      {
        showScreen(MENU_SCREEN::INFO);
        break;
      }
      logWarning("[Menu] " + toggleAction + " " + toggleName + " non possibile: " + error);
      errorText = error;
      screenUntilMs = now + ERROR_MS;
      showScreen(MENU_SCREEN::ERROR_MESSAGE);
    }
    else if (step != 0)
      showScreen(MENU_SCREEN::INFO);
    break;

  case MENU_SCREEN::ERROR_MESSAGE:
    if ((int32_t)(now - screenUntilMs) >= 0)
      showScreen(MENU_SCREEN::LIST);
    break;

  case MENU_SCREEN::DEVICE_TEST:
  {
    if (confirmPressed)
    {
      remoteMenuClose(); // aperta dall'app: si torna alla schermata normale (la prova, se in corso, continua)
      break;
    }
    MenuDeviceTest test;
    if (callbacks.deviceTest != nullptr)
      callbacks.deviceTest(test);
    if (!test.running)
    {
      if (testEndedMs == 0)
        testEndedMs = now;
      else if (now - testEndedMs >= APP_SEARCH_RESULT_MS)
      {
        remoteMenuClose();
        break;
      }
    }
    if (test.running != testShownRunning || (test.running && now - lastDrawMs >= TEST_REFRESH_MS))
      dirty = true;
    testShownRunning = test.running;
    break;
  }
  }

  if (!dirty)
    return;
  dirty = false;
  lastDrawMs = now;

  switch (screen)
  {
  case MENU_SCREEN::LIST:
    drawList();
    break;
  case MENU_SCREEN::CONNECTION:
    drawConnectionChange();
    break;
  case MENU_SCREEN::FILE_REMOTE:
    drawFileRemote();
    break;
  case MENU_SCREEN::SEARCH:
    drawSearch();
    break;
  case MENU_SCREEN::INFO:
    drawInfo();
    break;
  case MENU_SCREEN::DEVICE_TOGGLE:
    drawDeviceToggle();
    break;
  case MENU_SCREEN::ERROR_MESSAGE:
    drawError();
    break;
  case MENU_SCREEN::DEVICE_TEST:
    drawDeviceTest();
    break;
  }
}
