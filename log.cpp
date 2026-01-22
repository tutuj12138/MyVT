#include "log.h"
#include <stdarg.h>
#include <ntddk.h>
#include <stdio.h>

#define log(msg, ...) DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL, msg, __VA_ARGS__)


const char* log_level_names[] = {
    "ERROR",
    "WARN",
    "INFO",
    "DEBUG",
    "TRACE"
};

// 获取带毫秒的日期时间字符串
void get_current_datetime_string_with_ms(char* buffer, size_t buffer_size)
{
    LARGE_INTEGER system_time, local_time;
    TIME_FIELDS time_fields;

    KeQuerySystemTime(&system_time);
    ExSystemTimeToLocalTime(&system_time, &local_time);
    RtlTimeToTimeFields(&local_time, &time_fields);

    // 格式: yy:dd:mm HH:MM:SS.mmm
    sprintf_s(buffer, buffer_size, "%02hu:%02hu:%02hu %02hu:%02hu:%02hu.%03hu",
        time_fields.Year % 100,
        time_fields.Day,
        time_fields.Month,
        time_fields.Hour,
        time_fields.Minute,
        time_fields.Second,
        time_fields.Milliseconds);
}

void log_message(LOG_LEVEL level, const char* format, ...)
{
    char time_buffer[32];
    char buffer[512];
    va_list args;

    get_current_datetime_string_with_ms(time_buffer, sizeof(time_buffer));

    int prefix_length = sprintf_s(buffer, sizeof(buffer),
        "[%s] [%s] ", time_buffer, log_level_names[level]);

    if (prefix_length > 0) {
        va_start(args, format);
        vsprintf_s(buffer + prefix_length, sizeof(buffer) - prefix_length, format, args);
        va_end(args);
        log("%s", buffer);
    }
}

void log_message_with_tag(LOG_LEVEL level, const char* tag, const char* format, ...)
{
    char time_buffer[32];
    char buffer[512];
    va_list args;

    get_current_datetime_string_with_ms(time_buffer, sizeof(time_buffer));

    int prefix_length = sprintf_s(buffer, sizeof(buffer),
        "[%s] [%s] [%s] ", time_buffer, log_level_names[level], tag);

    if (prefix_length > 0) {
        va_start(args, format);
        vsprintf_s(buffer + prefix_length, sizeof(buffer) - prefix_length, format, args);
        va_end(args);

        log("%s", buffer);
    }
}