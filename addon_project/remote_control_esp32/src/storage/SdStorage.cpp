#include "SdStorage.h"

#include <SD.h>
#include <SPI.h>
#include <diskio_impl.h>
#include "BoardPins.h"
#include "system/Log.h"

// Tentativi sotto al filesystem: ogni tanto la scheda rifiuta un blocco e il driver SD di Arduino si arrende
// subito (per FatFs il file e' perso fino alla chiusura). Ripetere lo stesso settore e' sempre lecito, quindi
// qui si riprova: vale per ogni file, per le rinomine e per le letture.
static const int DISK_ATTEMPTS = 6;

// funzioni del driver SD di Arduino (sd_diskio.cpp), non dichiarate nel suo header
DSTATUS ff_sd_initialize(uint8_t pdrv);
DSTATUS ff_sd_status(uint8_t pdrv);
DRESULT ff_sd_read(uint8_t pdrv, uint8_t *buffer, DWORD sector, UINT count);
DRESULT ff_sd_write(uint8_t pdrv, const uint8_t *buffer, DWORD sector, UINT count);
DRESULT ff_sd_ioctl(uint8_t pdrv, uint8_t cmd, void *buff);

static void logDisk(const char *what, uint32_t sector, unsigned count, int attempt, DRESULT res)
{
  logWarning(String("[SD] ") + what + " settore " + String(sector) + " x" + String(count) +
             (res == RES_OK ? ": riuscita al tentativo " + String(attempt) : ": FALLITA dopo " + String(attempt) + " tentativi"));
}

// scheda assente o protetta: riprovare non serve
static bool worthRetry(DRESULT res)
{
  return res == RES_ERROR;
}

static DRESULT diskRead(unsigned char pdrv, unsigned char *buffer, uint32_t sector, unsigned count)
{
  DRESULT res = ff_sd_read(pdrv, buffer, sector, count);
  int attempt = 1;
  for (; worthRetry(res) && attempt < DISK_ATTEMPTS; attempt++)
  {
    delay(5 * attempt);
    res = ff_sd_read(pdrv, buffer, sector, count);
  }
  if (attempt > 1)
    logDisk("lettura", sector, count, attempt, res);
  return res;
}

static DRESULT diskWrite(unsigned char pdrv, const unsigned char *buffer, uint32_t sector, unsigned count)
{
  DRESULT res = ff_sd_write(pdrv, buffer, sector, count);
  int attempt = 1;
  for (; worthRetry(res) && attempt < DISK_ATTEMPTS; attempt++)
  {
    delay(5 * attempt);
    // dal secondo tentativo un settore alla volta: e' il comando piu' semplice per la scheda
    res = RES_OK;
    for (unsigned i = 0; i < count && res == RES_OK; i++)
      res = ff_sd_write(pdrv, buffer + i * 512, sector + i, 1);
  }
  if (attempt > 1)
    logDisk("scrittura", sector, count, attempt, res);
  return res;
}

static DSTATUS diskInit(unsigned char pdrv) { return ff_sd_initialize(pdrv); }
static DSTATUS diskStatus(unsigned char pdrv) { return ff_sd_status(pdrv); }
static DRESULT diskIoctl(unsigned char pdrv, unsigned char cmd, void *buff) { return ff_sd_ioctl(pdrv, cmd, buff); }

bool sdBegin(String *info)
{
  // numero di disco che SD.begin() prendera' (il primo libero); se SD e' gia' montata non si ritocca nulla
  BYTE pdrv = 0xFF;
  bool known = SD.cardType() == CARD_NONE && ff_diskio_get_drive(&pdrv) == ESP_OK && pdrv != 0xFF;

  // SPI.begin() è già stato chiamato dal display con i pin corretti: qui lo si riusa.
  if (!SD.begin(PIN_SD_CS, SPI, 20000000))
  {
    if (info)
      *info = "[SD] microSD non trovata o non formattata FAT32";
    return false;
  }

  if (known)
  {
    static const ff_diskio_impl_t impl = {
        .init = &diskInit, .status = &diskStatus, .read = &diskRead, .write = &diskWrite, .ioctl = &diskIoctl};
    ff_diskio_register(pdrv, &impl);
  }

  if (info)
  {
    *info = "[SD] montata, tipo " + String(SD.cardType()) + ", " +
            String((uint32_t)(SD.cardSize() / (1024ULL * 1024ULL))) + " MB";
    if (!SD.exists(SD_CONFIG_DIR))
    {
      *info += " - cartella " SD_CONFIG_DIR " assente";
    }
  }
  return true;
}
