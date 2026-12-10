#ifndef	__APP_CONFIG_H
#define __APP_CONFIG_H

#include <sdkconfig.h>
#include <esp_idf_version.h>

/**
 * @brief Console trace debug. Streams: serial + file (FS) + WebSocket.
 * 0: Disable
 * 1. Enable
*/
#define CONSOLE_TRACE_TASK_ENABLE               0
#define SERIAL_TRACE_TASK_ENABLE                1

/**
 * @brief Attach free heap (free RAM) to every SERIAL log line.
 *        Useful to detect memory leaks: the free heap is printed as
 *        a "H<heap> | " prefix in front of each log message.
 * 0: Disable
 * 1: Enable
*/
#define SERIAL_HEAP_TRACE_ENABLE                1

/**
 * @brief Attach a wall-clock timestamp (hh:mm:ss) to every SERIAL log line,
 *        printed before the free heap. Requires the system time to be set
 *        (RTC or SNTP; before that the time is the epoch and shows 00:00:00).
 * 0: Disable
 * 1: Enable
*/
#define SERIAL_TIME_TRACE_ENABLE                0

#if (CONSOLE_TRACE_TASK_ENABLE == 1)
#define CONSOLE_TRACE_ASYNC_TCP                 1
#define CONSOLE_TRACE_ASYNC_WEBSERVER           1
#define CONSOLE_TRACE_ASYNC_HTTP                1
#else
#define CONSOLE_TRACE_ASYNC_TCP                 0
#define CONSOLE_TRACE_ASYNC_WEBSERVER           0
#define CONSOLE_TRACE_ASYNC_HTTP                0
#endif
/**
 * @brief Master switch for writing the log to a FILE. It has priority over
 *        SD_CARD_ENABLE: 0 disables every channel, even when an SD card exists.
 * 0: serial only -> nothing is written to the file system, no backup file.
 * 1: writes the internal channel /ESP_LOG.TXT (framework events) and, when an SD
 *    card exists, the application channel /LOG_TRACE.TXT. Each target rotates at
 *    its size limit and is pruned down to LOG_TRACE_BACKUP_KEEP backups
 *    (THIoT_ESPLogTrace.h).
 */
#define APP_FS_LOG_ENABLE                       1

/**
 * @brief Route the application traces (FS_TAG_*, FS_PRINTF) to the internal channel.
 * 0: untouched - on an SD build they go to the SD channel (/LOG_TRACE.TXT)
 * 1: on an SD-less build (where SD_FS_SYSTEM is NAND_FS_SYSTEM) their records are
 *    written to /ESP_LOG.TXT instead, so one file holds both traces.
 * Only effective when SD_CARD_ENABLE == 0; see FS_PORT in THIoT_ESPLogTrace.h.
 */
#define APP_FS_LOG_ROUTE_INTERNAL               0

/**
 * @brief Core dump record
 * 0: Disable
 * 1: Enable
*/
#if (ESP_IDF_VERSION_MAJOR >= 4)
#define CORE_DUMP_TRACE_RECORD                  1 // 1. only for debug
#else
#define CORE_DUMP_TRACE_RECORD                  0
#endif

/**
 * @brief OTA confirmation
 * 0: Disable
 * 1: Enable
*/
#define OTA_CONFIRM_FIRMWARE_VALIDATION         1

/**
 * @brief OTA rollback
 * 0: Disable, it means that the firmware is valid after OTA update
 * 1: Enable, it means that the firmware is invalid after OTA update, and the firmware has to be confirmed valid by the application
*/
#define FIRMWARE_OTA_ROLLBACK_ENABLE            0

/** @brief configure kind of time zone
 * 0: TzTime type
 * 1: gtmOffset (recommend for accuracy)
*/
#define TIME_ZONE_TYPE_CFG                      1

/** @brief Mutex memory PFTicker
 *  NOTE: THIoT_PFTicker.cpp always uses the mutex mode:
 *        ticker_t carries the per-ticker semaphore and the scheduler takes it,
 *        so this has to stay 1.
*/
#define MUTEX_PLATFORM_TICKER                   1

/**
 * @brief reset esp after timeout if network disconnect
*/
#define NETWORK_CONNECTION_TIMEOUT_RESET        1

/* ESP32, ESP8266 is little endian, STM8 is big endian, AVR is little endian */
#define LITTLE_ENDIAN_TYPE                      1

/**@brief folder used by the application configuration files*/
#define APP_FOLDER_CFG_PATH                     "/CONFIG"

/**
 * @brief Replace to xRingBuff
 * 0: Disable
 * 1: Enable
*/
#define MESSAGE_QUEUE_REPLACE_X_RING_BUFFER     1

/**
 * @brief TCP client debug
 * 0: Disable
 * 1: Enable
*/
#define TCP_CLIENT_TRACE_START_ON_WIFI_EVENT    0

#define WEB_SERVER_REDIRECT_PORT_80_ENABLE      0

/**
 * @brief Calendar schedule runtime
 * 0: Disable
 * 1: Enable
*/
#define CALENDAR_SCHEDULE_ENABLE                1

#endif // __APP_CONFIG_H
