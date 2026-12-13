#ifndef _LOG_H
#define _LOG_H

// #define LOG_PREFIX_OFF

#define logError(message, ...) _log("ERROR", __FILE__, __func__, __LINE__, message, ##__VA_ARGS__);
#define    logOK(message, ...) _log("OK",    __FILE__, __func__, __LINE__, message, ##__VA_ARGS__);
#define  logInfo(message, ...) _log("INFO",  __FILE__, __func__, __LINE__, message, ##__VA_ARGS__);
#define      LOG(message, ...) _log(NULL,  __FILE__, __func__, __LINE__, message, ##__VA_ARGS__);

void logInit(const char *filename);

void logPuts(const char *message);

void _log(const char *prefix, const char *file, const char *func, const int line, const char *message, ...);


void logDestroy();

#endif
