/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "indication_queue.h"
#include "ft12_protocol.h"

#include <vector>

#include <catch.hpp>

namespace
{

    using Data = std::vector<uint8_t>;

    // Telegram lengths without the checksum, KNX Spec. 3.0 3/2/2 2.2.4 and 2.2.5: control field, source,
    // destination, length octet (and the extended control field) followed by TPCI and APDU. A standard frame with 3
    // data octets after the APCI has 11 octets, an extended frame with an APDU of 254 octets has 262.
    constexpr uint16_t SHORT_TELEGRAM_LENGTH = 11;
    constexpr uint16_t LONGEST_KNX_TELEGRAM_LENGTH = 262;

    // While the module sends the longest FT1.2 frame to the PC (FT_FRAME_SIZE octets of 11 bits at 19200 Bd, KNX Spec.
    // 3.0 3/6/2 6.4.2), short telegrams arrive from the bus at most every 12 characters of 13 bit times plus 50 bit
    // times of line idle at 9600 bit/s (3/2/2 2.3); the acknowledges of other devices are left out, so the number is an
    // upper limit: 7 short telegrams (261 * 11 / 19200 s against 206 bit times at 9600 bit/s, rounded up). Both times
    // in units of 1 / (19200 * 9600) s
    constexpr uint32_t FT12_BITS_PER_SECOND = 19200;
    constexpr uint32_t TP1_BITS_PER_SECOND = 9600;
    constexpr uint32_t TP1_CHARACTER_BIT_TIMES = 13;
    constexpr uint32_t TP1_LINE_IDLE_BIT_TIMES = 50;
    constexpr uint32_t SHORT_TELEGRAM_CHARACTERS = SHORT_TELEGRAM_LENGTH + 1;
    constexpr uint32_t LONGEST_FRAME_TIME = FT_FRAME_SIZE * FT12_CHARACTER_BITS * TP1_BITS_PER_SECOND;
    constexpr uint32_t SHORT_TELEGRAM_TIME =
            (SHORT_TELEGRAM_CHARACTERS * TP1_CHARACTER_BIT_TIMES + TP1_LINE_IDLE_BIT_TIMES) * FT12_BITS_PER_SECOND;
    constexpr uint32_t SHORT_TELEGRAMS_DURING_LONGEST_FRAME =
            (LONGEST_FRAME_TIME + SHORT_TELEGRAM_TIME - 1) / SHORT_TELEGRAM_TIME;

    // Each telegram takes at least one octet of the queue, so no more than SIZE telegrams fit. The loops below stop at
    // this limit and fail there, also if the tested code never ends them
    constexpr uint32_t MORE_TELEGRAMS_THAN_FIT = IndicationQueue::SIZE + 1;

    Data telegramOf(const uint16_t length, const uint8_t firstOctet)
    {
        Data telegram(length);
        for (uint16_t i = 0; i < length; i++)
        {
            telegram[i] = static_cast<uint8_t>(firstOctet + i);
        }
        return telegram;
    }

    bool put(IndicationQueue& queue, const Data& telegram)
    {
        return queue.put(telegram.data(), static_cast<uint16_t>(telegram.size()));
    }

    Data frontOf(const IndicationQueue& queue)
    {
        uint16_t length = 0;
        const uint8_t* telegram = queue.front(length);
        if (telegram == nullptr)
        {
            return {};
        }
        return Data(telegram, telegram + length);
    }

    /** Take all telegrams, oldest first */
    std::vector<Data> takeAll(IndicationQueue& queue)
    {
        std::vector<Data> telegrams;
        for (uint32_t taken = 0; (taken < MORE_TELEGRAMS_THAN_FIT) && !queue.empty(); taken++)
        {
            telegrams.push_back(frontOf(queue));
            queue.take();
        }
        REQUIRE(queue.empty());
        return telegrams;
    }

} // namespace

TEST_CASE("The queue returns the telegrams in the order they were put", "[IndicationQueue]")
{
    IndicationQueue queue;
    const Data first = telegramOf(LONGEST_KNX_TELEGRAM_LENGTH, 1);
    const Data second = telegramOf(SHORT_TELEGRAM_LENGTH, 2);
    const Data third = telegramOf(SHORT_TELEGRAM_LENGTH, 3);
    REQUIRE(put(queue, first));
    REQUIRE(put(queue, second));
    REQUIRE(frontOf(queue) == first);
    queue.take();
    // A telegram put after a take() goes behind the waiting ones
    REQUIRE(put(queue, third));
    REQUIRE(takeAll(queue) == std::vector<Data>{second, third});
    REQUIRE(frontOf(queue).empty());
}

TEST_CASE("A full queue refuses a telegram unchanged and takes it again after a take()", "[IndicationQueue]")
{
    IndicationQueue queue;
    std::vector<Data> putTelegrams;
    uint8_t number = 0;
    // The telegram that does not fit stays in the receive buffer of the bus (loop() in app_main.cpp)
    Data refused = telegramOf(SHORT_TELEGRAM_LENGTH, number);
    while (put(queue, refused))
    {
        REQUIRE(putTelegrams.size() < MORE_TELEGRAMS_THAN_FIT);
        putTelegrams.push_back(refused);
        number++;
        refused = telegramOf(SHORT_TELEGRAM_LENGTH, number);
    }
    REQUIRE_FALSE(put(queue, refused));

    // After the oldest one was taken, the refused telegram fits and goes behind the others
    REQUIRE(frontOf(queue) == putTelegrams.front());
    queue.take();
    REQUIRE(put(queue, refused));
    putTelegrams.erase(putTelegrams.begin());
    putTelegrams.push_back(refused);
    REQUIRE(takeAll(queue) == putTelegrams);
}

TEST_CASE("The longest telegram fits with the short ones that arrive while it goes to the PC", "[IndicationQueue]")
{
    IndicationQueue queue;
    REQUIRE(put(queue, telegramOf(LONGEST_KNX_TELEGRAM_LENGTH, 1)));
    uint32_t shortTelegrams = 0;
    while (put(queue, telegramOf(SHORT_TELEGRAM_LENGTH, 2)))
    {
        REQUIRE(shortTelegrams < MORE_TELEGRAMS_THAN_FIT);
        shortTelegrams++;
    }
    REQUIRE(shortTelegrams >= SHORT_TELEGRAMS_DURING_LONGEST_FRAME);
}

TEST_CASE("A telegram longer than the empty queue or without an octet is refused", "[IndicationQueue]")
{
    IndicationQueue queue;
    const Data longest = telegramOf(IndicationQueue::LONGEST_TELEGRAM_LENGTH, 1);
    const Data tooLong = telegramOf(IndicationQueue::LONGEST_TELEGRAM_LENGTH + 1, 1);
    REQUIRE_FALSE(put(queue, tooLong));
    REQUIRE_FALSE(put(queue, Data{}));
    REQUIRE(queue.empty());
    REQUIRE(put(queue, longest));
    REQUIRE(takeAll(queue) == std::vector<Data>{longest});
}

TEST_CASE("clear() removes all telegrams, take() on an empty queue does nothing", "[IndicationQueue]")
{
    IndicationQueue queue;
    queue.take();
    REQUIRE(queue.empty());
    const Data shortOne = telegramOf(SHORT_TELEGRAM_LENGTH, 2);
    const Data longest = telegramOf(LONGEST_KNX_TELEGRAM_LENGTH, 3);
    REQUIRE(put(queue, longest));
    REQUIRE(put(queue, shortOne));

    // A reset of the link deletes the telegrams that wait (KNX Spec. 3.0 3/6/2 6.4.6 p.27, reset() in app_main.cpp);
    // the queue then takes new telegrams from the start
    queue.clear();
    REQUIRE(queue.empty());
    REQUIRE(frontOf(queue).empty());
    REQUIRE(put(queue, shortOne));
    REQUIRE(takeAll(queue) == std::vector<Data>{shortOne});
}
