#include "RemoteSettingsStore.h"

#include <SD.h>
#include <mbedtls/base64.h>
#include <vector>
#include "SettingsValidator.h"
#include "devices/EspDevices.h"
#include "joystick/JoystickConfig.h"
#include "storage/SdStorage.h"
#include "system/Log.h"
#include "wireless/WirelessConfig.h"

struct Section
{
  const char *name;
  const char *path;
  bool list; // il file contiene una lista e si sostituisce per intero
};

static const Section SECTIONS[] = {
    {"main_settings", SD_MAIN_SETTINGS, false},
    {"joystick", SD_JOYSTICK_CONFIG, false},
    {"wireless", SD_WIRELESS_CONFIG, false},
    {"espDevices", SD_ESP_DEVICES, true},
};
static const int SECTION_COUNT = sizeof(SECTIONS) / sizeof(SECTIONS[0]);

// ---------------------------------------------------------------------------
// Lettura
// ---------------------------------------------------------------------------

// File grezzo. true anche se non esiste ('doc' resta un oggetto, o una lista, vuoto)
static bool readFile(const char *path, JsonDocument &doc, bool list = false)
{
  if (list)
    doc.to<JsonArray>();
  else
    doc.to<JsonObject>();
  if (!SD.exists(path))
    return true;
  File file = SD.open(path, FILE_READ);
  if (!file)
    return false;
  DeserializationError error = deserializeJson(doc, file);
  file.close();
  return !error && (list ? doc.is<JsonArray>() : doc.is<JsonObject>());
}

static bool isHex(const String &text, const char *pattern) // 'x' = cifra esadecimale
{
  if (text.length() != strlen(pattern))
    return false;
  for (size_t i = 0; i < text.length(); i++)
  {
    if (pattern[i] == 'x' ? !isHexadecimalDigit(text[i]) : text[i] != pattern[i])
      return false;
  }
  return true;
}

static String normalizeMac(String mac)
{
  mac.trim();
  mac.toUpperCase();
  return mac;
}

bool remoteSettingsRead(const SettingsModel &current, JsonDocument &out, String &error)
{
  for (const Section &section : SECTIONS)
  {
    if (section.list)
      continue;
    JsonDocument raw;
    if (!readFile(section.path, raw))
    {
      error = String("impossibile leggere ") + section.path;
      return false;
    }
  }

  JsonDocument main;
  SettingsModel model = current;
  bool loaded = false;
  SettingsModel fromFile = SettingsModel::load(SD_MAIN_SETTINGS, true, &loaded);
  if (loaded)
    model = fromFile;
  model.toJson(main);
  out["main_settings"] = main;

  JoystickConfig j;
  j.loadFromFile(SD_JOYSTICK_CONFIG);
  JsonObject joystick = out["joystick"].to<JsonObject>();
  joystick["enableJoystick"] = j.enableJoystick;
  joystick["pinSwitch"] = j.pinSwitch;
  joystick["pinAnalogX"] = j.pinAnalogX;
  joystick["pinAnalogY"] = j.pinAnalogY;
  joystick["autoCalibrate"] = j.autoCalibrate;
  joystick["centerX"] = j.centerX;
  joystick["centerY"] = j.centerY;
  joystick["deadZone"] = j.deadZone;
  joystick["reverseAnalog"] = j.reverseAnalog;

  WirelessConfig w;
  w.loadFromFile(SD_WIRELESS_CONFIG);
  JsonObject wireless = out["wireless"].to<JsonObject>();
  wireless["sessionTimeoutS"] = w.sessionTimeoutS;
  wireless["heartbeatActiveMs"] = w.heartbeatActiveMs;
  wireless["heartbeatIdleS"] = w.heartbeatIdleS;
  wireless["missedHeartbeats"] = w.missedHeartbeats;
  wireless["rediscoveryS"] = w.rediscoveryS;
  wireless["pairAttempts"] = w.pairAttempts;
  wireless["pairTimeoutS"] = w.pairTimeoutS;
  wireless["fastRetryS"] = w.fastRetryS;
  wireless["longPressS"] = w.longPressS;
  wireless["remoteModemSleep"] = w.remoteModemSleep;

  // se il file e' illeggibile manca solo questa parte: le altre impostazioni restano modificabili
  JsonDocument devices;
  if (readFile(SD_ESP_DEVICES, devices, true))
  {
    JsonArray list = out["espDevices"].to<JsonArray>();
    for (JsonObjectConst item : devices.as<JsonArrayConst>())
    {
      JsonObject device = list.add<JsonObject>();
      device["deviceName"] = item["deviceName"] | "";
      device["ip"] = item["ip"] | "";
      device["macAdress"] = normalizeMac(item["macAdress"] | "");
      device["deviceColor"] = espDevicesColorOf(item);
      device["devicePassword"] = item["devicePassword"] | "";
      device["enable"] = item["enable"] | true;
    }
  }

  if (out.overflowed())
  {
    error = "memoria insufficiente";
    return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Validazione (stessi limiti nell'app: RemoteSettingModel.ts)
// ---------------------------------------------------------------------------

struct IntRange
{
  const char *key;
  long min, max;
};

static const IntRange JOYSTICK_RANGES[] = {
    {"centerX", 0, 4095},
    {"centerY", 0, 4095},
    {"deadZone", 1, 2000},
};

// massimi compatibili con i tipi di WirelessConfig
static const IntRange WIRELESS_RANGES[] = {
    {"sessionTimeoutS", 1, 3600},
    {"heartbeatActiveMs", 100, 60000},
    {"heartbeatIdleS", 1, 3600},
    {"missedHeartbeats", 1, 255},
    {"rediscoveryS", 5, 3600},
    {"pairAttempts", 1, 20},
    {"pairTimeoutS", 2, 60},
    {"fastRetryS", 5, 3600},
    {"longPressS", 0, 60}, // 0: pressione lunga disattivata
};

static String checkRange(JsonObjectConst section, const IntRange &range)
{
  JsonVariantConst v = section[range.key];
  if (v.is<long>() && v.as<long>() >= range.min && v.as<long>() <= range.max)
    return "";
  return String(range.key) + " deve essere un numero intero tra " + range.min + " e " + range.max;
}

static String checkBool(JsonObjectConst section, const char *key)
{
  return section[key].is<bool>() ? "" : String(key) + " deve essere true o false";
}

// Pin liberi della scheda: gli altri sono di display, microSD, flash, USB, BOOT e LED (README, "Pin della scheda")
static bool isFreePin(long pin)
{
  return (pin >= 0 && pin <= 3) || (pin >= 16 && pin <= 20) || pin == 23;
}

static String validateJoystick(JsonObjectConst s)
{
  for (const char *key : {"enableJoystick", "autoCalibrate", "reverseAnalog"})
  {
    String e = checkBool(s, key);
    if (e.length() > 0)
      return e;
  }
  for (const IntRange &range : JOYSTICK_RANGES)
  {
    String e = checkRange(s, range);
    if (e.length() > 0)
      return e;
  }
  for (const char *key : {"pinSwitch", "pinAnalogX", "pinAnalogY"})
  {
    if (!s[key].is<int>())
      return String(key) + " deve essere un numero intero";
  }
  if (!s["enableJoystick"].as<bool>())
    return "";
  int sw = s["pinSwitch"], x = s["pinAnalogX"], y = s["pinAnalogY"];
  if (!isFreePin(sw))
    return "pinSwitch non valido (0-3, 16-20, 23)";
  if (x < 0 || x > 3 || y < 0 || y > 3) // ADC solo sui GPIO 0-6, di cui 4-6 occupati
    return "pinAnalogX e pinAnalogY devono essere tra 0 e 3";
  if (sw == x || sw == y || x == y)
    return "i pin del joystick devono essere tutti diversi";
  return "";
}

static String validateWireless(JsonObjectConst s)
{
  for (const IntRange &range : WIRELESS_RANGES)
  {
    String e = checkRange(s, range);
    if (e.length() > 0)
      return e;
  }
  if (s["fastRetryS"].as<long>() > s["rediscoveryS"].as<long>())
    return "fastRetryS non deve superare rediscoveryS";
  return checkBool(s, "remoteModemSleep");
}

static String validateDevices(JsonArrayConst list)
{
  if (list.size() > ESP_DEVICES_MAX)
    return String("espDevices: al massimo ") + ESP_DEVICES_MAX + " dispositivi";
  std::vector<String> macs;
  for (JsonVariantConst item : list)
  {
    // deviceColor non serve: non si sceglie qui (lo manda il dispositivo, vedi mergeDevices)
    for (const char *key : {"deviceName", "ip", "macAdress", "devicePassword"})
    {
      if (!item[key].is<const char *>())
        return String("espDevices: ") + key + " mancante o non valido";
    }
    String name = item["deviceName"].as<String>(), mac = normalizeMac(item["macAdress"].as<String>());
    IPAddress ip;
    if (name.length() < 1 || name.length() > 32)
      return "espDevices: deviceName deve avere da 1 a 32 caratteri";
    if (!ip.fromString(item["ip"].as<String>()) || ip.type() != IPv4 || (uint32_t)ip == 0)
      return "espDevices: ip non valido per " + name;
    if (!isHex(mac, "xx:xx:xx:xx:xx:xx"))
      return "espDevices: macAdress non valido per " + name;
    if (item["devicePassword"].as<String>().length() > 64)
      return "espDevices: devicePassword troppo lunga per " + name;
    if (!item["enable"].is<bool>())
      return "espDevices: enable deve essere true o false per " + name;
    for (const String &other : macs)
    {
      if (other == mac)
        return "espDevices: macAdress ripetuto " + mac;
    }
    macs.push_back(mac);
  }
  return "";
}

static String validateMain(JsonObjectConst s)
{
  for (JsonPairConst kv : s)
  {
    String e = validateSettingsValue(kv.key().c_str(), kv.value());
    if (e.length() > 0)
      return e;
  }
  return "";
}

// ---------------------------------------------------------------------------
// Salvataggio
// ---------------------------------------------------------------------------

static bool writeVerified(const String &path, JsonDocument &doc)
{
  File out = SD.open(path, FILE_WRITE);
  if (!out)
    return false;
  size_t written = serializeJsonPretty(doc, out);
  out.close();
  JsonDocument check;
  File in = SD.open(path, FILE_READ);
  bool ok = in && written == measureJsonPretty(doc) && !deserializeJson(check, in) &&
            check.as<JsonVariantConst>() == doc.as<JsonVariantConst>();
  if (in)
    in.close();
  return ok;
}

// La lista richiesta sostituisce quella del file; per i dispositivi gia' presenti (stesso MAC) restano i campi extra.
// deviceColor non e' modificabile: resta quello del file (lo aggiorna il dispositivo a ogni accoppiamento); per un
// dispositivo nuovo si prende quello della richiesta (l'app lo conosce da getInfoHello), se manca bianco.
static void mergeDevices(JsonArrayConst file, JsonArrayConst requested, JsonArray merged)
{
  for (JsonObjectConst item : requested)
  {
    JsonObject device = merged.add<JsonObject>();
    String mac = normalizeMac(item["macAdress"].as<String>());
    String color = espDevicesColorOf(item);
    for (JsonObjectConst old : file)
    {
      if (normalizeMac(old["macAdress"] | "") == mac)
      {
        device.set(old);
        color = espDevicesColorOf(old);
        break;
      }
    }
    for (const char *key : {"deviceName", "ip", "devicePassword", "enable"})
      device[key] = item[key];
    device["macAdress"] = mac;
    device.remove("color"); // nome dei file precedenti
    device["deviceColor"] = color;
  }
}

bool remoteSettingsSave(const SettingsModel &current, JsonDocument &request, int &code, String &error)
{
  code = 400;
  if (!request.is<JsonObject>())
  {
    error = "il corpo deve essere un oggetto JSON";
    return false;
  }

  JsonDocument effective;
  if (!remoteSettingsRead(current, effective, error))
  {
    code = 500;
    return false;
  }

  // 1) valori risultanti: quelli attuali piu' quelli della richiesta
  JsonDocument files[SECTION_COUNT];
  bool changed[SECTION_COUNT] = {};
  for (int i = 0; i < SECTION_COUNT; i++)
  {
    const Section &section = SECTIONS[i];
    if (section.list && request[section.name].isUnbound())
      continue;
    if (!readFile(section.path, files[i], section.list))
    {
      code = 500;
      error = String("impossibile leggere ") + section.path;
      return false;
    }
    JsonVariant requested = request[section.name];
    if (section.list)
    {
      if (!requested.is<JsonArray>())
      {
        error = String(section.name) + " deve essere una lista";
        return false;
      }
      error = validateDevices(requested.as<JsonArrayConst>());
      if (error.length() > 0)
        return false;
      JsonDocument merged;
      mergeDevices(files[i].as<JsonArrayConst>(), requested.as<JsonArrayConst>(), merged.to<JsonArray>());
      changed[i] = merged.as<JsonVariantConst>() != files[i].as<JsonVariantConst>();
      if (merged.overflowed())
      {
        code = 500;
        error = "memoria insufficiente";
        return false;
      }
      files[i] = merged;
      continue;
    }
    if (requested.isNull())
      continue;
    if (!requested.is<JsonObject>())
    {
      error = String(section.name) + " deve essere un oggetto JSON";
      return false;
    }
    JsonObject target = effective[section.name];
    for (JsonPair kv : requested.as<JsonObject>())
    {
      const char *key = kv.key().c_str();
      if (target[key].isNull())
      {
        error = String("chiave sconosciuta: ") + section.name + "." + key;
        return false;
      }
      if (files[i][key].as<JsonVariantConst>() != kv.value())
        changed[i] = true;
      target[key] = kv.value();
      files[i][key] = kv.value(); // i campi extra del file restano
      if (strcmp(key, "wifiNetworks") == 0)
      {
        // sostituiti dalla lista
        files[i].remove("ssidWIFI");
        files[i].remove("passwordWIFI");
      }
    }
  }

  // 2) validazione di tutto, prima di scrivere
  error = validateMain(effective["main_settings"]);
  if (error.length() == 0)
    error = validateJoystick(effective["joystick"]);
  if (error.length() == 0)
    error = validateWireless(effective["wireless"]);
  if (error.length() > 0)
    return false;

  // 3) file temporanei verificati
  code = 500;
  for (int i = 0; i < SECTION_COUNT; i++)
  {
    if (!changed[i])
      continue;
    if (files[i].overflowed() || !writeVerified(String(SECTIONS[i].path) + ".tmp", files[i]))
    {
      for (int k = 0; k <= i; k++)
        if (changed[k])
          SD.remove(String(SECTIONS[k].path) + ".tmp");
      error = "scrittura su microSD fallita";
      return false;
    }
  }

  // 4) sostituzione; se una fallisce si rimettono gli originali gia' sostituiti (restano in .bak)
  bool hadOriginal[SECTION_COUNT] = {};
  for (int i = 0; i < SECTION_COUNT; i++)
  {
    if (!changed[i])
      continue;
    String path = SECTIONS[i].path, tmp = path + ".tmp", bak = path + ".bak";
    if (SD.exists(bak))
      SD.remove(bak);
    hadOriginal[i] = SD.exists(path);
    bool moved = !hadOriginal[i] || SD.rename(path, bak);
    if (moved && SD.rename(tmp, path))
      continue;

    if (moved && hadOriginal[i])
      SD.rename(bak, path);
    for (int k = 0; k < i; k++)
    {
      if (!changed[k])
        continue;
      String done = SECTIONS[k].path;
      SD.remove(done);
      if (hadOriginal[k])
        SD.rename(done + ".bak", done);
    }
    for (int k = i; k < SECTION_COUNT; k++)
      if (changed[k])
        SD.remove(String(SECTIONS[k].path) + ".tmp");
    logWarning("[Settings] salvataggio fallito su " + path + ", ripristinati gli originali");
    error = "salvataggio su microSD fallito";
    return false;
  }
  code = 200;
  return true;
}

// ---------------------------------------------------------------------------
// Autenticazione
// ---------------------------------------------------------------------------

bool remoteSettingsAuthorized(const SettingsModel &current, const String &authorization)
{
  const size_t MAX_AUTHORIZATION = 512;
  const String prefix = "Basic ";
  if (current.deviceName.isEmpty() || current.devicePassword.isEmpty())
    return false;
  if (authorization.length() > MAX_AUTHORIZATION || !authorization.startsWith(prefix))
    return false;
  String encoded = authorization.substring(prefix.length());
  std::vector<unsigned char> decoded(encoded.length() + 1);
  size_t len = 0;
  if (mbedtls_base64_decode(decoded.data(), decoded.size(), &len, (const unsigned char *)encoded.c_str(),
                            encoded.length()) != 0)
    return false;
  String expected = current.deviceName + ":" + current.devicePassword;
  if (len != expected.length())
    return false;
  // confronto a tempo costante
  unsigned char difference = 0;
  for (size_t i = 0; i < len; i++)
    difference |= decoded[i] ^ (unsigned char)expected[i];
  return difference == 0;
}
