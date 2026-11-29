#include "RemoteMenu.h"

#include "BoardPins.h"
#include "display/Display.h"
#include "system/Log.h"

// il font del display (6x8 px a dimensione 1) non ha le lettere accentate
static const int16_t CHAR_W = 6;

enum class MENU_ITEM
{
  FILE_REMOTE,
  SEARCH_ESP32,
  DEVICES,
  INFO,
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
    {"FILE", "REMOTE", "microSD in rete"},
    {"RICERCA", "ESP32", "aggiorna gli IP"},
    {"DISPOSITIVI", "ESP32", "espDevices.json"},
    {"INFO", "", "stato e rete"},
    {"ESCI", "", "chiude il menu"},
};
static const int ITEM_COUNT = (int)MENU_ITEM::COUNT;

enum class MENU_SCREEN
{
  LIST,        // elenco delle voci
  FILE_REMOTE, // riavvio in modalita' SD in corso
  SEARCH_WIP,  // ricerca ESP32: "WIP" per SEARCH_WIP_MS, poi il menu si chiude
  INFO,        // pagine di informazioni (voci DISPOSITIVI ESP32 e INFO)
  ERROR_MESSAGE // messaggio di errore per ERROR_MS, poi torna all'elenco
};

static const uint32_t SEARCH_WIP_MS = 10000;
static const uint32_t ERROR_MS = 2000;
static const uint32_t INFO_REFRESH_MS = 1000;

static RemoteMenuCallbacks callbacks;
static bool active = false;
static MENU_SCREEN screen = MENU_SCREEN::LIST;
static int selected = 0;
static int infoPage = 0;
// pagine mostrate dalla schermata INFO: callbacks.infoPages o callbacks.devicePages
static std::vector<MenuInfoPage> (*pagesProvider)() = nullptr;
static const char *pagesEmptyTitle = "INFO";
static const char *pagesEmptyText = "nessuna info";
static uint32_t screenUntilMs = 0; // fine della schermata WIP / errore
static uint32_t lastDrawMs = 0;
static int shownSeconds = -1;      // conto alla rovescia della schermata WIP
static bool dirty = true;
static String errorText = "";
static int lastHorizontal = 0;     // -1 sinistra, +1 destra, 0 nessuna: si scorre solo sul fronte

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
  showScreen(MENU_SCREEN::LIST);
  displaySetOn(true); // il menu si vede anche se lo schermo era spento
  logInfo("[Menu] aperto");
}

void remoteMenuClose()
{
  if (!active)
    return;
  active = false;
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

  const MenuItemText &item = ITEMS[selected];
  String line1 = item.line1;
  String line2 = item.line2;
  const int16_t innerW = boxW - 8;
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
  displayPrintCentered(description, boxY + 98, fitSize(description, innerW, 2), RGB565_YELLOW);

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

static void drawSearchWip(int seconds)
{
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("RICERCA ESP32", 24, 2, RGB565_CYAN);
  displayPrintCentered("WIP", 80, 7, RGB565_ORANGE);
  displayPrintCentered("in sviluppo", 150, 2, RGB565_WHITE);
  displayPrintCentered("esco tra " + String(seconds) + " s", 196, 2, RGB565_DARKGREY);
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
    gfx->setTextColor(RGB565_WHITE);
    gfx->setCursor(rowX, valueY);
    gfx->print(value);
    if (row.dotColor >= 0) // pallino colorato dopo il valore (es. colore del dispositivo)
    {
      int16_t dotX = rowX + 7 + (value.length() > 0 ? (int16_t)value.length() * CHAR_W * size + 7 : 0);
      gfx->fillCircle(dotX, valueY + 4 * size - 1, 7, (uint16_t)row.dotColor);
      gfx->drawCircle(dotX, valueY + 4 * size - 1, 7, RGB565_DARKGREY);
    }
  }

  String footer = "SW indietro";
  if (pages.size() > 1)
    footer = "<  " + footer + "   " + String(infoPage + 1) + "/" + String(pages.size()) + "  >";
  displayPrintCentered(footer, 228, 1, RGB565_LIGHTGREY);
  displayFlush();
}

// ---------------------------------------------------------------------------
// Logica
// ---------------------------------------------------------------------------

static void confirmSelected()
{
  switch ((MENU_ITEM)selected)
  {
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
    logInfo("[Menu] RICERCA ESP32 (WIP)");
    screenUntilMs = millis() + SEARCH_WIP_MS;
    shownSeconds = -1;
    showScreen(MENU_SCREEN::SEARCH_WIP);
    break;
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

void remoteMenuUpdate(J_DIRECTION direction, bool confirmPressed)
{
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

  case MENU_SCREEN::FILE_REMOTE:
    break; // il riavvio e' gia' programmato: si aspetta

  case MENU_SCREEN::SEARCH_WIP:
  {
    int32_t remainingMs = (int32_t)(screenUntilMs - now);
    if (remainingMs <= 0)
    {
      logInfo("[Menu] RICERCA ESP32: fine WIP, torno al comportamento normale");
      remoteMenuClose();
      return;
    }
    int seconds = (remainingMs + 999) / 1000;
    if (seconds != shownSeconds)
    {
      shownSeconds = seconds;
      dirty = true;
    }
    break;
  }

  case MENU_SCREEN::INFO:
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

  case MENU_SCREEN::ERROR_MESSAGE:
    if ((int32_t)(now - screenUntilMs) >= 0)
      showScreen(MENU_SCREEN::LIST);
    break;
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
  case MENU_SCREEN::FILE_REMOTE:
    drawFileRemote();
    break;
  case MENU_SCREEN::SEARCH_WIP:
    drawSearchWip(shownSeconds);
    break;
  case MENU_SCREEN::INFO:
    drawInfo();
    break;
  case MENU_SCREEN::ERROR_MESSAGE:
    drawError();
    break;
  }
}
