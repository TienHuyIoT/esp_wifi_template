#ifndef	__ESP_TASK_CONFIG_H
#define __ESP_TASK_CONFIG_H

#include <Arduino.h>

// 1. Task create/delete timing, used by THIoT_ESPTaskHelper.h
#define TASK_DELETE_DELAY_MS            10U
#define TASK_CREATE_DELAY_MS            200U
#define TASK_DELETE_USING_TICKER        0

// 2. Task monitor config, ticker based (MONITOR_TASK_HANDLER = 1 enables a real task)
#define TASK_MONITOR_RUNNING_CORE       -1
#define TASK_MONITOR_STACK              (1024U * 2)
#define TASK_MONITOR_PRIORITY           3
#define TASK_MONITOR_NAME               "Monitor"

// 3. Task trace log config
#define TASK_TRACE_LOG_STATIC           1
#define TASK_TRACE_LOG_RUNNING_CORE     1
#define TASK_TRACE_LOG_STACK            (1024U * 3 + 512)
#define TASK_TRACE_LOG_PRIORITY         3
#define TASK_TRACE_LOG_NAME             "log_trace"
#if (TASK_TRACE_LOG_STATIC == 1)
extern StackType_t  *_log_trace_xStack;
extern StaticTask_t *_log_trace_xTaskBuffer;
#endif
extern TaskHandle_t _log_trace_task_handle;

// 4. Task ping service config, static task
#define TASK_PING_SERVICE_STATIC        1
#define TASK_PING_SERVICE_RUNNING_CORE  1
#define TASK_PING_SERVICE_STACK         (1024U * 2 + 512)
#define TASK_PING_SERVICE_PRIORITY      3
#define TASK_PING_SERVICE_NAME          "ping_service"
#if (TASK_PING_SERVICE_STATIC == 1)
extern StackType_t  *_ping_service_xStack;
extern StaticTask_t *_ping_service_xTaskBuffer;
#endif
extern TaskHandle_t _ping_service_task_handle;

// 5. Task web socket config, static task
#define TASK_WEB_SOCKET_STATIC          1
#define TASK_WEB_SOCKET_RUNNING_CORE    1
#define TASK_WEB_SOCKET_STACK           (1024U * 5)
#define TASK_WEB_SOCKET_PRIORITY        3
#define TASK_WEB_SOCKET_NAME            "web_socket"
#if (TASK_WEB_SOCKET_STATIC == 1)
extern StackType_t  *_web_socket_xStack;
extern StaticTask_t *_web_socket_xTaskBuffer;
#endif
extern TaskHandle_t _web_socket_task_handle;

// 6. Task console config, static task
#define TASK_CONSOLE_TRACE_STATIC       1
#define TASK_CONSOLE_TRACE_RUNNING_CORE 1
#define TASK_CONSOLE_TRACE_STACK        (1024U * 4 + 512)
#define TASK_CONSOLE_TRACE_PRIORITY     3
#define TASK_CONSOLE_TRACE_NAME         "console_trace"
#if (TASK_CONSOLE_TRACE_STATIC == 1)
extern StackType_t  *_console_trace_xStack;
extern StaticTask_t *_console_trace_xTaskBuffer;
#endif
extern TaskHandle_t _console_trace_task_handle;

// 7. Task Async TCP
extern TaskHandle_t _async_service_task_handle;
// 8. Task LwIP
extern TaskHandle_t _lwIP_TaskHandle;
// 9. Task Arduino Loop
extern TaskHandle_t loopTaskHandle;

#endif // __ESP_TASK_CONFIG_H