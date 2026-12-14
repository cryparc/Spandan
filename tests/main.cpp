#include "TestHarness.h"

#include <exception>
#include <iostream>

int main()
{
    try
    {
        runOscillatorTests();
        std::cout << "[PASS] OscillatorTests\n";

        runFilterTests();
        std::cout << "[PASS] FilterTests\n";

        runAdsrTests();
        std::cout << "[PASS] AdsrTests\n";

        runFifoTests();
        std::cout << "[PASS] FifoTests\n";

        #ifdef SPANDAN_HAS_JUCE
            runAllocationTests();
            std::cout << "[PASS] AllocationTests\n";
        #endif

        std::cout << "\n[PASS] All SPANDAN Engine Tests Passed.\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "\n[FAIL] " << e.what() << "\n";
        return 1;
    }
}
