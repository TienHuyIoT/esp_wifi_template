#include <driver/sdmmc_types.h>
#ifdef ESP32
#include <ff.h>          /* f_mkfs / ff_memalloc: FATFS API cho SD qua SPI */
#endif
#include <esp_idf_version.h>
#include "THIoT_ESPConfig.h"
#include "THIoT_ESPFSHandle.h"
#include "THIoT_PFSerialTrace.h"
#include "THIoT_ESPLogTrace.h"
#include "THIoT_ESPSDFSClass.h"

#if (defined SD_CARD_ENABLE) && (SD_CARD_ENABLE == 1)
/* Includes ------------------------------------------------------------------*/
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 1)
#include <FS.h>
#include <SD.h>
#include <SPI.h>
#endif

/* Private typedef -----------------------------------------------------------*/

/* Private define ------------------------------------------------------------*/

/* Private macro -------------------------------------------------------------*/
#define SD_FS_TAG_CONSOLE(...)  CONSOLE_TAG_LOGI("[SD]", __VA_ARGS__)

#define SD_FS_TAG_ESP_LOG(...)  ESP_FS_TAG_LOGI("[SD]", __VA_ARGS__)

RTC_NOINIT_ATTR int noInitSdFormat;

#ifdef ESP8266
#if(HTH_SDFS_HANDLE)
SDFSClass::SDFSClass()
: fs::FS(FSImplPtr(new sdfs::SDFSImpl()))
{
}

SDFSClass::~SDFSClass(){}

boolean SDFSClass::begin(uint8_t csPin, uint32_t cfg) 
{
  sdfs::SDFSImpl* sd = static_cast<sdfs::SDFSImpl*>(getImpl().get());
  sd->setConfig(SDFSConfig(csPin, cfg));
  return (boolean)sd->begin();
}

uint8_t SDFSClass::type() {
  if (!_impl) {
      SD_FS_TAG_CONSOLE("[type] FS not mounted\n");
      return CARD_NONE;
  }
    sdfs::SDFSImpl* sd = static_cast<sdfs::SDFSImpl*>(getImpl().get());
    return sd->type();
}

bool SDFSClass::info64(FSInfo64& info)
{
  if (!_impl) {
      SD_FS_TAG_CONSOLE("[info64] FS not mounted\n");
      return false;
  }
  SD_FS_TAG_CONSOLE("[info64] updated\n");
  sdfs::SDFSImpl* sd = static_cast<sdfs::SDFSImpl*>(getImpl().get());
  info.blockSize = 512;
  info.usedBytes = 0x40000000ULL; // add for fun
  info.totalBytes = (uint64_t)sd->totalClusters() * (uint64_t)sd->blocksPerCluster() * (uint64_t)info.blockSize;
  return true;
}

SDFSClass SDFSHandle;
#endif
#endif

ESPSdCard::ESPSdCard(/* args */)
{
  _sdCardStatus = false;
}

ESPSdCard::~ESPSdCard()
{
}

#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 1) && (defined ESP32)
boolean ESPSdCard::begin(SPIClass &spi)
#else
boolean ESPSdCard::begin()
#endif
{
  uint8_t cardType;
  uint64_t cardSize;
  uint64_t usedBytes;

#if (defined SD_POWER_ENABLE) && (SD_POWER_ENABLE == 1)
  SD_POWER_PINMODE_INIT();
  SD_POWER_OFF();
  delay(10); // add timeout to supply power to sd card
  SD_POWER_ON();
  delay(10); // add timeout to supply power to sd card
#endif
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 0)
  if (!SD_FS_SYSTEM.begin("/sdcard", false, isFormatON(), SDMMC_FREQ_HIGHSPEED, SDMMC_MAX_OPEN_FILES))
  {
    SD_FS_TAG_CONSOLE("Card Mount Failed");
    _sdCardStatus = false;
    return false;
  }
#else
  SD_NSS_PINMODE_INIT();
  SD_NSS_RELEASE();
  delay(10); // Fixed: add timeout to release the sd card before mount
#ifdef ESP32
  // Init SD card with SPI clock = 80Mhz
  // https://github.com/espressif/esp-idf/issues/1008
  // format_if_empty = isFormatON(): the vi tri chi co format_if_mount_failed, dung de
  // cuu the bi hong phan vung (mount that bai -> format roi mount lai).
  if (!SD_FS_SYSTEM.begin(SD_NSS_PIN, spi, 80E6, "/sd", SDMMC_MAX_OPEN_FILES, isFormatON()))
#elif defined(ESP8266)
  if (!SD_FS_SYSTEM.begin(SD_NSS_PIN, SPI_FULL_SPEED))
#endif
  {
    SD_FS_TAG_CONSOLE("Card Mount Failed");
    _sdCardStatus = false;
    return false;
  }
#endif
  SD_FS_TAG_CONSOLE("Card Mount Succeed");
  _sdCardStatus = true;

#ifdef ESP32
  cardSize = SD_FS_SYSTEM.cardSize() / (1024ULL * 1024ULL);
  usedBytes = SD_FS_SYSTEM.usedBytes() / (1024ULL * 1024ULL);
  cardType = SD_FS_SYSTEM.cardType();  
#elif defined(ESP8266)
#if(HTH_SDFS_HANDLE)
  FSInfo64 fs_info;
  SD_FS_SYSTEM.info64(fs_info);
  cardSize = fs_info.totalBytes / (1024ULL * 1024ULL);
  usedBytes = fs_info.usedBytes / (1024ULL * 1024ULL);
  cardType = SD_FS_SYSTEM.type();
#else
  cardSize = SD.size64() / (1024ULL * 1024ULL);
  usedBytes = 0x40000000ULL / (1024ULL * 1024ULL); // add for fun
  cardType = SD.type();
#endif
#endif

  SD_FS_TAG_CONSOLE("cardType = %u", cardType);
  if (cardType == CARD_NONE)
  {
    SD_FS_TAG_CONSOLE("No SD_FS_SYSTEM card attached");
    return false;
  }

  if (cardType == CARD_MMC)
  {
    SD_FS_TAG_CONSOLE("Type: MMC");
  }
  else if (cardType == CARD_SD)
  {
    SD_FS_TAG_CONSOLE("Type: SDSC");
  }
  else if (cardType == CARD_SDHC)
  {
    SD_FS_TAG_CONSOLE("Type: SDHC");
  }
  else
  {
    SD_FS_TAG_CONSOLE("Type: UNKNOWN");
  }

  SD_FS_TAG_CONSOLE("Card Size %lluMB, used %lluMB", cardSize, usedBytes);

  /* Co "format o lan boot ke tiep" (web: /get?param_wifi=format_sd_card).
   * Xu ly cho CA HAI interface: SDMMC (SD_MMC.format()) va SPI (f_mkfs).
   * Chay ngay sau khi mount, truoc khi app mo bat ky file log nao. */
  if (isFormatON()) {
    formatOFF();
    int formatErr = format();
    if (formatErr == 0) {
      SD_FS_TAG_ESP_LOG("[SD] Format SD card succeed!");
    }
    else {
      SD_FS_TAG_ESP_LOG("[SD] Format SD card failure! err = %d", formatErr);
    }

    CONSOLE_FLUSH();
    delay(150);
    ESP.restart();
  }
  return true;
}

/**
 * @brief get the free space of SD card
*/
uint64_t ESPSdCard::freeSpace() {
  uint64_t space = FS_HANDLE_SD_FREE_SPACE_SIZE_LIMIT;
  if (_sdCardStatus) {
    uint64_t cardSize = SD_FS_SYSTEM.cardSize();
    uint64_t usedBytes = SD_FS_SYSTEM.usedBytes();
    if (cardSize > usedBytes) {
      space = cardSize - usedBytes;
    }
  }
  SD_FS_TAG_CONSOLE("SD free space: %llu", space);
  return space;
}

/**
 * @brief Format the mounted SD card (FAT). Xem chu thich trong header.
 * @return 0 = thanh cong, khac 0 = ma loi (FRESULT / esp_err_t / -N).
 */
int ESPSdCard::format()
{
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 0)
  /* Duong SDMMC: core da co san SDMMCFS::format() (f_mkfs tren drive "0:"). */
  int err = (int)SD_FS_SYSTEM.format();
  SD_FS_TAG_CONSOLE("SD_MMC::format() = %d", err);
  return err;
#elif defined(ESP32)
  /* Duong SD qua SPI (ESP32): core SDFS KHONG co format() -> goi FATFS f_mkfs truc tiep,
   * cung cach core SDMMCFS::format() lam. */
  if (!_sdCardStatus)
  {
    SD_FS_TAG_CONSOLE("format: SD card is not mounted");
    return -1;
  }
#if (ESP_IDF_VERSION_MAJOR < 4)
  /* Core fork (espressif:esp32 1.0.6_web485_v2_enc - IDF 3.3.5) KHONG co
   * SDFS::sectorSize(): FAT logical sector cua the SD luon la 512 B (SD spec)
   * nen dung hang so va chi kiem tra the da san sang qua cardSize(). */
  const size_t sectorSize = 512U;
  if (SD_FS_SYSTEM.cardSize() == 0)
  {
    SD_FS_TAG_CONSOLE("format: card not ready (cardSize = 0)");
    return -2;
  }
#else
  if (SD_FS_SYSTEM.sectorSize() == 0)
  {
    SD_FS_TAG_CONSOLE("format: sector size = 0 (card not ready)");
    return -2;
  }
#endif

  /* Firmware chi mount mot volume FATFS (the SD) nen drive la "0:"
   * (giong gia dinh cua core SDMMCFS::format()). */
  char drv[3] = {'0', ':', 0};
  const size_t workSize = 4096;
  void *work = ff_memalloc(workSize);
  if (work == NULL)
  {
    SD_FS_TAG_CONSOLE("format: khong du RAM cho work buffer");
    return -3;
  }

  /* allocation unit: 16 KB, clamp trong [sector, 128 * sector]
   * (giong esp_vfs_fat_get_allocation_unit_size cua IDF). */
#if (ESP_IDF_VERSION_MAJOR < 4)
  size_t sector = sectorSize;
#else
  size_t sector = SD_FS_SYSTEM.sectorSize();
#endif
  size_t allocUnit = 16U * 1024U;
  if (allocUnit < sector)       { allocUnit = sector; }
  if (allocUnit > sector * 128U) { allocUnit = sector * 128U; }

  FRESULT res = f_mkfs(drv, FM_ANY, (DWORD)allocUnit, work, (UINT)workSize);
  free(work);

  SD_FS_TAG_CONSOLE("f_mkfs(%s, au=%u) = %d", drv, (unsigned)allocUnit, (int)res);
  return (FR_OK == res) ? 0 : (int)res;
#else
  /* ESP8266 (thu vien SDFS ngoai): khong co API format. */
  return -4;
#endif
}

ESPSdCard SDCard;

#endif // (defined SD_CARD_ENABLE) && (SD_CARD_ENABLE == 1)
