#pragma once
#include <Arduino.h>
#if defined(ASE_QUEUED_LOG)
bool aseStartLogTask();
void aseLogf(const char* fmt,...) __attribute__((format(printf,1,2)));
#define ASE_LOGF aseLogf
#define ASE_LOGLN(s) aseLogf("%s\n",s)
#else
#define ASE_LOGF Serial.printf
#define ASE_LOGLN Serial.println
#endif
