#ifndef LOG_MONITOR_H
#define LOG_MONITOR_H

#ifndef LOG_MONITOR_SEMIHOSTING
#define LOG_MONITOR_SEMIHOSTING 0
#endif

void log_init(void);

#if LOG_MONITOR_SEMIHOSTING
void log_printf(const char *level, const char *fmt, ...);
#define LOG_INFO(...)  log_printf("INFO ", __VA_ARGS__)
#define LOG_WARN(...)  log_printf("WARN ", __VA_ARGS__)
#define LOG_ERROR(...) log_printf("ERROR", __VA_ARGS__)
#define LOG_DEBUG(...) log_printf("DEBUG", __VA_ARGS__)
#else
#define LOG_INFO(...)  ((void)0)
#define LOG_WARN(...)  ((void)0)
#define LOG_ERROR(...) ((void)0)
#define LOG_DEBUG(...) ((void)0)
#endif

#endif
