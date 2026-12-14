// C:\Users\HUY-GAMING\Documents\Arduino\hardware\espressif\esp32\tools\sdk\include\fatfs\ffconf.h
// #define FF_FS_LOCK		CONFIG_FATFS_FS_LOCK

#ifndef	__ESP_SDFS_CLASS_H
#define __ESP_SDFS_CLASS_H

#include <Arduino.h>
#include "THIoT_ESPConfig.h"

#if (defined SD_CARD_ENABLE) && (SD_CARD_ENABLE == 1)
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 1) && (defined ESP32)
#include <SPI.h>
#endif
#include "THIoT_ESPBoard.h"

#define SDMMC_MAX_OPEN_FILES    5 // Maximum number of open files for SDMMC

#if (SD_SPI_INTERFACE == 0)
#define SD_FS_SYSTEM SD_MMC
#else
#ifdef ESP32
#define SD_FS_SYSTEM SD
#elif defined(ESP8266)
#include <SDFS.h>

#define HTH_SDFS_HANDLE 1

typedef enum {
    CARD_NONE,
    CARD_MMC,
    CARD_SD,
    CARD_SDHC,
    CARD_UNKNOWN
} sdcard_type_t;

/* Make the same API with SD class */
#if (HTH_SDFS_HANDLE)
class SDFSClass : public fs::FS
{

public:
    SDFSClass();
    ~SDFSClass();

    boolean begin(uint8_t csPin, uint32_t cfg = SPI_HALF_SPEED);
    uint8_t type();

    /**
     * SDFS::info64 geting is very slow by freeClusterCount()
     * So we declared owner info64 function to improvement speed
    */
    bool info64(FSInfo64& info);
private:
};

extern SDFSClass SDFSHandle;
#define SD_FS_SYSTEM SDFSHandle
#else
// using SDFS instead of SD for almost every case
#define SD_FS_SYSTEM SDFS
#endif // #if (0)

#endif // defined(ESP8266)
#endif // (SD_SPI_INTERFACE == 0)

/*
SD POWER
DIR: 	OUTPUT
HIGH:	SD off
LOW:	SD on
*/
#if (defined SD_POWER_ENABLE) && (SD_POWER_ENABLE == 1)
#if (SD_POWER_PIN != -1)
#define SD_POWER_PINMODE_INIT()         pinMode(SD_POWER_PIN, OUTPUT_OPEN_DRAIN)
#define SD_POWER_ON()                   digitalWrite(SD_POWER_PIN, LOW)
#define SD_POWER_OFF()                  digitalWrite(SD_POWER_PIN, HIGH)
#else
#define SD_POWER_PINMODE_INIT() 
#define SD_POWER_ON()           
#define SD_POWER_OFF()          
#endif
#endif

/*
SD INTERFACE
*/
#define SD_NSS_PINMODE_INIT()           pinMode(SD_NSS_PIN, OUTPUT)
#define SD_NSS_RELEASE()                digitalWrite(SD_NSS_PIN, HIGH)
#define SD_SCK_PIN     			        SPI_SCK_PIN
#define SD_MISO_PIN     		        SPI_MISO_PIN
#define SD_MOSI_PIN     		        SPI_MOSI_PIN   

/* Magic cua co "format o lan boot ke tiep" (luu trong RTC_NOINIT).
 * Bumped 2026-12-12: ban build SPI truoc day khong xu ly co nay (block format bi
 * #if SD_SPI_INTERFACE == 0) nen gia tri cu co the van con trong RTC RAM; doi magic
 * de khong vo tinh format the ngay sau khi update firmware. */
#define SD_FORMAT_MAGIC_NUM             0x5D0F5A17U
extern RTC_NOINIT_ATTR int noInitSdFormat;

#define FS_NAND_FILE_SIZE_LIMITED       (1024U * 100U) // 100KByte

typedef enum : uint8_t {
    FS_NAND_HANDLER_TYPE = 0,
    SD_CARD_HANDLER_TYPE
} fsMemoryHandler_t;

class ESPSdCard
{
private:
    boolean _sdCardStatus;
public:
    ESPSdCard(/* args */);
    ~ESPSdCard();
    boolean statusIsOk() { return _sdCardStatus; }
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 1) && (defined ESP32)
    boolean begin(SPIClass &spi);
#else
    boolean begin();
#endif
    uint64_t freeSpace();
    /**
     * @brief Format the mounted SD card (FAT, FM_ANY).
     *        Works for both interfaces: SD_MMC -> core SDMMCFS::format(),
     *        SD (SPI) -> FATFS f_mkfs() on the mounted volume.
     *        ALL DATA ON THE CARD IS DESTROYED - call only when no file is open
     *        (the web "Format SD" flow does it at boot, before logs are opened).
     * @return 0 on success, otherwise an error code (FRESULT / esp_err_t / -N).
     */
    int format();
    void formatON() { noInitSdFormat = SD_FORMAT_MAGIC_NUM; }
    void formatOFF() { noInitSdFormat = 0; }
    boolean isFormatON() { return (SD_FORMAT_MAGIC_NUM == noInitSdFormat); }
};

extern ESPSdCard SDCard;

#endif // (defined SD_CARD_ENABLE) && (SD_CARD_ENABLE == 1)

#endif // __ESP_SDFS_CLASS_H