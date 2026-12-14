#include "TestHarness.h"
#include "AudioFifo.h"

#include <atomic>
#include <cstdint>
#include <thread>

void runFifoTests()
{
    constexpr uint32_t totalItems = 1000000;
    spandan::AudioFifo<spandan::ScopeFrame, 1024> fifo;
    std::atomic<bool> producerDone{false};

    std::thread producer([&]()
                         {
        for (uint32_t seq = 0; seq < totalItems; ++seq)
        {
            const float val = static_cast<float>(seq);
            const spandan::ScopeFrame frame{ val, val, val };
            while (!fifo.push(frame))
                std::this_thread::yield();
        }
        producerDone.store(true, std::memory_order_release); });

    uint32_t expectedSeq = 0;
    std::thread consumer([&]()
                         {
        spandan::ScopeFrame frame;
        while (expectedSeq < totalItems)
        {
            if (fifo.pop(frame))
            {
                const float expected = static_cast<float>(expectedSeq);
                SPANDAN_ASSERT(frame.master == expected);
                SPANDAN_ASSERT(frame.osc1 == expected);
                SPANDAN_ASSERT(frame.osc2 == expected);
                ++expectedSeq;
            }
            else if (producerDone.load(std::memory_order_acquire))
            {
                // Drain remaining items; break if empty after producer finished
                if (!fifo.pop(frame))
                    break;
                const float expected = static_cast<float>(expectedSeq);
                SPANDAN_ASSERT(frame.master == expected);
                ++expectedSeq;
            }
            else
            {
                std::this_thread::yield();
            }
        } });

    producer.join();
    consumer.join();

    SPANDAN_ASSERT(expectedSeq == totalItems);
}
