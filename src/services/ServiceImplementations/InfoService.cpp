#include "InfoService.h"
#include <mbedtls/base64.h>
#include <vector>

// This Service works to manage information about status of system and various information (like ip, authorization, information like communication, etc.)

InfoService::InfoService()
{
  isOperative = false;
}

StatusInfo InfoService::infoSuccess()
{
    return getStatusInfoByHttpCode(HTTP_CODE::OK);
}

String InfoService::getIp()
{
    return getServerByCollector()->getIp();
}

String InfoService::getMacAdress()
{
    return getServerByCollector()->getMacAdress();
}

String InfoService::getInfo()
{
    String info = "WIP, info visualizated here";
    return info;
}

boolean InfoService::loginValidate(String deviceName, String devicePwd)
{
    SettingsModel s = settingService->getSettings();
    if (s.deviceName == deviceName && s.devicePassword == devicePwd)
    {
        return true;
    }
    else
    {
        return false;
    }
}

void InfoService::onInitServiceCollector()
{
    settingService = ((SettingService *)servicesCollector.getService("SettingService"));
    isOperative = true;
}

// Non usa request->authenticate(): il codificatore base64 del core va a capo ogni 72 caratteri e con
// credenziali lunghe il confronto della libreria fallirebbe (scrivendo anche oltre il suo buffer).
boolean InfoService::checkAuthorization(const String &authorization)
{
    const size_t MAX_AUTHORIZATION = 512;
    const String prefix = "Basic ";
    if (authorization.length() > MAX_AUTHORIZATION || !authorization.startsWith(prefix))
    {
        return false;
    }
    String encoded = authorization.substring(prefix.length());
    std::vector<unsigned char> decoded(encoded.length() + 1);
    size_t decodedLen = 0;
    if (mbedtls_base64_decode(decoded.data(), decoded.size(), &decodedLen, (const unsigned char *)encoded.c_str(), encoded.length()) != 0)
    {
        return false;
    }

    SettingsModel s = settingService->getSettings();
    if (s.deviceName.isEmpty() || s.devicePassword.isEmpty())
    {
        return false;
    }
    String expected = s.deviceName + ":" + s.devicePassword;
    if (decodedLen != expected.length())
    {
        return false;
    }
    // confronto a tempo costante
    unsigned char difference = 0;
    for (size_t i = 0; i < decodedLen; i++)
    {
        difference |= decoded[i] ^ (unsigned char)expected[i];
    }
    return difference == 0;
}

boolean InfoService::isAvaible()
{
  return isOperative;
}

InfoEsp32Model InfoService::getHelloInfo()
{
    InfoEsp32Model info = InfoEsp32Model();
    info.deviceName = getServerByCollector()->getName();
    info.ip = getIp();
    info.macAdress = getMacAdress();
    info.deviceColor = deviceColorNormalize(settingService->getSettings().deviceColor);
    return info;
}
