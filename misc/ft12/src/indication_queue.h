/*
 *  indication_queue.h - Telegrams from the bus that wait for the FT1.2 interface
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef FT12_INDICATION_QUEUE_H_
#define FT12_INDICATION_QUEUE_H_

#include <cstdint>

/**
 * @brief Telegrams from the bus, in the order of reception, that wait until the FT1.2 interface sends the next frame.
 * @details The sblib has one receive buffer; while it holds a telegram, the bus acknowledges no further one. loop()
 *          moves each received telegram here at once, also while a sent frame waits for its ACK, so that the receive
 *          buffer is free again for the next telegram. The telegrams are stored one after the other, each after its
 *          length, without gaps, so that the oldest one is always contiguous; take() moves the rest to the front.
 */
class IndicationQueue
{
    static constexpr uint16_t LENGTH_FIELD_LENGTH = sizeof(uint16_t); //!< Octets of the length before each telegram

public:
    /** @brief Size of the queue in octets, the lengths of the telegrams included. */
    static constexpr uint16_t SIZE = 512;

    /** @brief Longest telegram that the empty queue takes, in octets. */
    static constexpr uint16_t LONGEST_TELEGRAM_LENGTH = SIZE - LENGTH_FIELD_LENGTH;

    /**
     * @brief Append a telegram.
     * @param telegram       The telegram without the checksum
     * @param telegramLength Length of the telegram in octets, 1 to @ref LONGEST_TELEGRAM_LENGTH
     * @return false if it does not fit or has no octet; the queue is unchanged then
     */
    bool put(const uint8_t* telegram, uint16_t telegramLength);

    /**
     * @brief The oldest telegram.
     * @param telegramLength Gets its length in octets, 0 if the queue is empty
     * @return The oldest telegram, nullptr if the queue is empty
     */
    [[nodiscard]] const uint8_t* front(uint16_t& telegramLength) const;

    /** @brief Remove the oldest telegram, nothing if the queue is empty. */
    void take();

    /** @brief Remove all telegrams. */
    void clear();

    /** @brief Whether no telegram waits. */
    [[nodiscard]] bool empty() const { return used == 0; }

private:
    uint8_t buffer[SIZE] = {}; //!< The telegrams, each after its length
    uint16_t used = 0;         //!< Octets in use from the start of buffer
};

#endif /* FT12_INDICATION_QUEUE_H_ */
