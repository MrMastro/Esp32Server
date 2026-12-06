#include "SettingService.h"
#include <models/InitialSettingSaveModel/InitialSettingSaveModel.h>

SettingService::SettingService()
{
    settings = new SettingsModel();
    isOperative = false;
}

SettingsModel SettingService::getSettings()
{
    if (!isOperative)
    {
        // todo throwError(ERROR_CODE::SERVICE_ERROR, "Service not avaible, error to load settings", "getSettingByName");
        return SettingsModel();
    }
    return *settings;
}

LedPresetListModel SettingService::getPresets()
{
    if (!isOperative)
    {
        return LedPresetListModel();
    }
    return *presets;
}

void SettingService::setPresets(LedPresetListModel *p)
{
    presets = p;
}

String SettingService::getJsonSettings()
{
    if (!isOperative)
    {
        // todo throwError(ERROR_CODE::SERVICE_ERROR, "Service not avaible, error to load settings", "getSettingByName");
        return String();
    }
    return settings->toJson();
}

boolean SettingService::saveSettings(String path, SettingsModel s)
{
    String content = s.toJson();
    if (!writeFile(path, content))
    {
        serialService->logWarning("An Error has occurred while save settings", getNameService(), "saveSettings");
        return false;
    }
    return true;
}

boolean SettingService::saveInitialSettings(String path, InitialSettingSaveModel s)
{
    settings->initialEffect = s.initialEffect;
    settings->initialDeltaT = s.initialDeltaT;
    settings->initialColors = s.initialColors;
    String content = settings->toJson();
    if (!writeFile(path, content))
    {
        serialService->logWarning("An Error has occurred while save settings", getNameService(), "saveSettings");
        return false;
    }
    return true;
}

boolean SettingService::saveColorCalibration(String path, TYPE_STRIP strip, const ColorCalibrationModel &calibration)
{
    SettingsModel updated = *settings;
    if (strip == TYPE_STRIP::WS2811)
        updated.ledSettings.calibrationWs2811 = calibration;
    else if (strip == TYPE_STRIP::WS2811_MATRIX)
        updated.ledSettings.calibrationWs2811Matrix = calibration;
    else
        return false;
    String content = updated.toJson();
    if (!writeFile(path, content))
    {
        serialService->logWarning("An Error has occurred while save color calibration", getNameService(), "saveColorCalibration");
        return false;
    }
    *settings = updated;
    return true;
}

boolean SettingService::changeSetting(String key, String value)
{
    SettingsModel newSettings;
    newSettings.fromJson(settings->toJson());
    serialService->logInfoln(newSettings.toJson(),"changeSetting");
    if (key == "communicationMode")
    {
        newSettings.communicationMode = value;
        saveSettings(SETTINGS_FILE_LOCATION_PATH, newSettings);
        return true;
    }
    else if (key == "debug")
    {
        newSettings.debug = (value == "true");
        return saveSettings(SETTINGS_FILE_LOCATION_PATH, newSettings);
    }
    else
    {
        return false;
    }
}

void SettingService::loadSettings(String path)
{
    // Monta LittleFS. Su una scheda nuova (o dopo un cambio di tabella partizioni) la partizione non contiene
    // un file system valido: la si formatta, così si crea settings.json con le impostazioni di default e il
    // dispositivo resta configurabile (hotspot + app, procedura di benvenuto o caricamento impostazioni).
    if (!LittleFS.begin(false))
    {
        serialService->logWarning("LittleFS non montabile (scheda nuova o file system assente): formatto la partizione", getNameService(), "loadSettings(String path)");
        if (!LittleFS.begin(true))
        {
            // Nemmeno formattando: si parte comunque con le impostazioni di default, solo in memoria
            serialService->logWarning("Formattazione LittleFS fallita: impostazioni di default solo in memoria (non salvabili)", getNameService(), "loadSettings(String path)");
            settings->fromJson(SettingsModel::getDefault().toJson());
            isOperative = true;
            return;
        }
    }

    String fileContent = "";

    // Verifica se il file esiste
    if (LittleFS.exists(path))
    {
        File file;
        // Apri il file in modalità lettura
        file = LittleFS.open(path, "r");
        if (!file)
        {
            ((SerialService *)getServiceByCollector("SerialService"))->logWarning("Errore nell'aprire il file", getNameService(), "loadSettings(String path)");
            Serial.println("Errore nell'aprire il file");
            isOperative = false;
            return;
        }

        // Leggi il contenuto del file e immagazzinalo in una stringa
        while (file.available())
        {
            fileContent += (char)file.read();
        }
        file.close();
    }
    else
    {
        serialService->logWarning("File non trovato, path: " + path, getNameService(), "loadSettings(String path)");
        serialService->logWarning("Carico impostazioni di default", getNameService(), "loadSettings(String path)");
        String pathFolder = SETTINGS_FOLDER_LOCATION_PATH;
        if (!LittleFS.mkdir(pathFolder)) {
            Serial.println("Errore nella creazione della cartella");
        } else {
            Serial.println("Cartella creata con successo");
        }
        String defaultContent = SettingsModel::getDefault().toJson();
        writeFile(path, defaultContent, true);
        fileContent = defaultContent;
    }

    if (fileContent.isEmpty())
    {
        serialService->logWarning("Contenuto del file vuoto", getNameService(), "loadSettings(String path)");
        serialService->logWarning("Carico impostazioni di default", getNameService(), "loadSettings(String path)");
        fileContent = SettingsModel::getDefault().toJson();
    }
    // carico il contenuto di filecontent dentro loadSettings
    boolean res = settings->fromJson(fileContent);
    serialService->logInfoln("Testo da file\n" + fileContent, getNameService(), settings->debug);
    if (!res)
    {
        serialService->logWarning("Errore file json, ripristino json", getNameService(), "loadSettings(String path)");
        SettingsModel defaultSettingsModel = SettingsModel::getDefault();
        String defaultContent = defaultSettingsModel.toJson();
        writeFile(path, defaultContent);
        fileContent = defaultContent;
        settings->fromJson(defaultContent);
    }
    isOperative = true;
}

void SettingService::onInitServiceCollector()
{
    serialService = ((SerialService *)getServiceByCollector("SerialService"));
}

boolean SettingService::writeFile(String &path, String &content, bool create)
{
    // Crea e scrivi il contenuto predefinito nel file
    File file = LittleFS.open(path, "w", create);
    if (!file)
    {
        serialService->logWarning("Errore nella creazione del file", getNameService(), "loadSettings(String path)");
        isOperative = false;
        return false;
    }
    file.print(content);
    file.close();
    return true;
}