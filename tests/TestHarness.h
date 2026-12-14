#pragma once

#include <iostream>
#include <stdexcept>
#include <string>

#define SPANDAN_ASSERT(cond)                                                                                                  \
    do                                                                                                                        \
    {                                                                                                                         \
        if (!(cond))                                                                                                          \
        {                                                                                                                     \
            throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) + " — Assertion failed: " #cond); \
        }                                                                                                                     \
    } while (false)

void runOscillatorTests();
void runFilterTests();
void runAdsrTests();
void runFifoTests();
void runAllocationTests();
