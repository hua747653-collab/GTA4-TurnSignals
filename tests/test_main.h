#pragma once

#include <cstdio>

extern int g_failures;

void TestMemory();
void TestMinHook();
void TestSettings();
void TestTap();
void TestController();
void TestNativeResolve();

#define CHECK(cond)                                                                  \
    do                                                                               \
    {                                                                                \
        if (!(cond))                                                                 \
        {                                                                            \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);               \
            ++g_failures;                                                            \
        }                                                                            \
    } while (0)
