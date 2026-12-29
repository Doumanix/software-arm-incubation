/*
 *  test_scene.cpp - The function "Scene" of an input: recall a scene, with or without saving it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MARGIN_MS = 4;          //!< the application runs in steps of 1 ms
    constexpr unsigned LONG_KEYPRESS_MS = 500; //!< the basic setting of the product, 33268 = 0.5 s
    constexpr unsigned SHORT_KEYPRESS_MS = 100;
    constexpr unsigned HOLD_MS = 300;
    constexpr unsigned MILLISECONDS_100 = 100;
    constexpr unsigned SECONDS_1 = 1;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;

    constexpr uint8_t SCENE_1 = 0;   //!< scene 1 goes on the bus as 0
    constexpr uint8_t SCENE_64 = 63; //!< the highest scene
    constexpr unsigned SAVE_Msk = 0x80;

    using Values = std::vector<unsigned>;

    /// The objects 0 (for a switching input next to the scenes), 2 (scene) and 5 (lock) of both channels with the flags
    /// of the ETS product
    std::vector<GroupObjectSetup> sceneObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_SCENE), FLAGS_COMM_TRANS, BYTE_1));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    Values scenes(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_SCENE));
    }

    /// The contact of a key that is released: open if the key is the closed contact, else closed
    bool restingContact(const Trigger keyIs)
    {
        return keyIs == Trigger::Opening;
    }

    /// Loads @p image, the key of @p channel is released and the application starts without a start-up delay
    void startScene(In2Device& device, ParameterImage& image, const uint8_t channel, const Trigger keyIs)
    {
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(image, sceneObjects());
        device.setContact(channel, restingContact(keyIs));
        device.powerUp();
    }

    void pressKey(In2Device& device, const uint8_t channel, const Trigger keyIs)
    {
        device.setContact(channel, !restingContact(keyIs));
    }

    void releaseKey(In2Device& device, const uint8_t channel, const Trigger keyIs)
    {
        device.setContact(channel, restingContact(keyIs));
    }

    /// The key is held for @p heldMs between the debounced changes, then the debounced release passes
    void holdKey(In2Device& device, const uint8_t channel, const Trigger keyIs, const unsigned heldMs)
    {
        pressKey(device, channel, keyIs);
        device.advance(heldMs);
        releaseKey(device, channel, keyIs);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A scene is recalled when the contact closes or opens", "[scene]")
{
    const uint8_t channel = GENERATE(0, 1);
    const Trigger when = GENERATE(Trigger::Closing, Trigger::Opening);
    const uint8_t scene = GENERATE(as<uint8_t>{}, SCENE_1, SCENE_64);
    ParameterImage image;
    image.setScene(channel, SceneMode::Recall, when, scene);
    In2Device device;
    startScene(device, image, channel, Trigger::Closing); // the contact is open: the key is the closed contact

    device.moveContact(channel, true);
    if (when == Trigger::Closing)
    {
        CHECK(scenes(device, channel) == Values{scene});
    }
    else
    {
        CHECK(scenes(device, channel).empty());
    }
    device.moveContact(channel, false);
    CHECK(scenes(device, channel) == Values{scene});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "A scene is recalled with every contact change", "[scene]")
{
    ParameterImage image;
    image.setScene(1, SceneMode::RecallBothEdges, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 1, Trigger::Closing);

    device.moveContact(1, true);
    device.moveContact(1, false);
    CHECK(scenes(device, 1) == Values{SCENE_64, SCENE_64});
}

TEST_CASE_METHOD(In2TestFixture, "With saving a short keypress recalls the scene when the key is released", "[scene]")
{
    const uint8_t channel = GENERATE(0, 1);
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    image.setScene(channel, SceneMode::RecallOrSave, keyIs, SCENE_64);
    In2Device device;
    startScene(device, image, channel, keyIs);

    pressKey(device, channel, keyIs);
    device.advance(SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
    releaseKey(device, channel, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(scenes(device, channel) == Values{SCENE_64});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "With saving a long keypress saves the scene and the release sends nothing", "[scene]")
{
    const uint8_t channel = GENERATE(0, 1);
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    const uint8_t scene = GENERATE(as<uint8_t>{}, SCENE_1, SCENE_64);
    ParameterImage image;
    image.setScene(channel, SceneMode::RecallOrSave, keyIs, scene);
    In2Device device;
    startScene(device, image, channel, keyIs);

    pressKey(device, channel, keyIs);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(scenes(device, channel) == Values{scene | SAVE_Msk});

    device.advance(HOLD_MS); // saved once
    releaseKey(device, channel, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(scenes(device, channel) == Values{scene | SAVE_Msk});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "The time for the long keypress of a scene ends exactly at its limit", "[scene]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    ParameterImage image;
    image.setScene(0, SceneMode::RecallOrSave, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    holdKey(device, 0, Trigger::Closing, heldMs);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(scenes(device, 0) == Values{SCENE_64});
    }
    else
    {
        CHECK(scenes(device, 0) == Values{SCENE_64 | SAVE_Msk});
    }
}

namespace
{
    /// A setting of the time for the long keypress and the time in milliseconds it means
    struct LongKeypressSetting
    {
        uint16_t inputTime; //!< the parameter of the input
        uint16_t basicTime; //!< the basic setting
        unsigned milliseconds;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The time for the long keypress of a scene is the input's own or the basic setting",
                 "[scene]")
{
    // 0 takes the basic setting; bit 15 set is milliseconds in the other bits, bit 15 clear is seconds
    const LongKeypressSetting setting = GENERATE(
            LongKeypressSetting{MILLISECONDS_FLAG | MILLISECONDS_100, DEFAULT_LONG_KEYPRESS_TIME, MILLISECONDS_100},
            LongKeypressSetting{SECONDS_1, DEFAULT_LONG_KEYPRESS_TIME, SECONDS_1 * MILLISECONDS_PER_SECOND},
            LongKeypressSetting{0, MILLISECONDS_FLAG | MILLISECONDS_100, MILLISECONDS_100});
    ParameterImage image;
    image.setWord(ParameterOffset::LONG_KEYPRESS_BASIC, setting.basicTime);
    image.setScene(1, SceneMode::RecallOrSave, Trigger::Closing, SCENE_1, setting.inputTime);
    In2Device device;
    startScene(device, image, 1, Trigger::Closing);

    holdKey(device, 1, Trigger::Closing, setting.milliseconds - MARGIN_MS);
    CHECK(scenes(device, 1) == Values{SCENE_1});
    holdKey(device, 1, Trigger::Closing, setting.milliseconds + MARGIN_MS);
    CHECK(scenes(device, 1) == Values{SCENE_1, SCENE_1 | SAVE_Msk});
}

TEST_CASE_METHOD(In2TestFixture, "Saving with both contact changes is not known and stays silent", "[scene]")
{
    ParameterImage image;
    image.setScene(0, SceneMode::SaveBothEdges, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    holdKey(device, 0, Trigger::Closing, SHORT_KEYPRESS_MS);
    holdKey(device, 0, Trigger::Closing, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A locked input sends no scene until it is released", "[scene]")
{
    const SceneMode mode = GENERATE(SceneMode::Recall, SceneMode::RecallBothEdges, SceneMode::RecallOrSave);
    ParameterImage image;
    image.setScene(0, mode, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    lock(device, 0, LOCKED);
    holdKey(device, 0, Trigger::Closing, SHORT_KEYPRESS_MS);
    holdKey(device, 0, Trigger::Closing, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);

    lock(device, 0, RELEASED);
    device.advance(MARGIN_MS);
    CHECK(device.sentCount() == 0); // nothing is sent when the lock ends
    holdKey(device, 0, Trigger::Closing, SHORT_KEYPRESS_MS);
    CHECK_FALSE(scenes(device, 0).empty());
}

TEST_CASE_METHOD(In2TestFixture, "The lock of one scene input does not stop the other one", "[scene]")
{
    ParameterImage image;
    image.setScene(0, SceneMode::Recall, Trigger::Closing, SCENE_1);
    image.setScene(1, SceneMode::Recall, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    lock(device, 0, LOCKED);
    holdKey(device, 0, Trigger::Closing, SHORT_KEYPRESS_MS);
    holdKey(device, 1, Trigger::Closing, SHORT_KEYPRESS_MS);
    CHECK(scenes(device, 0).empty());
    CHECK(scenes(device, 1) == Values{SCENE_64});
}

TEST_CASE_METHOD(In2TestFixture, "A scene key that is held when the lock begins counts as released", "[scene]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    image.setScene(0, SceneMode::RecallOrSave, keyIs, SCENE_64);
    In2Device device;
    startScene(device, image, 0, keyIs);

    pressKey(device, 0, keyIs);
    device.advance(SHORT_KEYPRESS_MS);
    lock(device, 0, LOCKED);
    device.advance(LONG_KEYPRESS_MS); // no saving while locked
    releaseKey(device, 0, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0); // and no recall when the key is released
}

TEST_CASE_METHOD(In2TestFixture, "A scene key that is held when the lock ends acts after it is pressed again",
                 "[scene]")
{
    ParameterImage image;
    image.setScene(0, SceneMode::RecallOrSave, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    lock(device, 0, LOCKED);
    pressKey(device, 0, Trigger::Closing);
    device.advance(SHORT_KEYPRESS_MS);
    lock(device, 0, RELEASED);
    device.advance(LONG_KEYPRESS_MS); // the key does not count: no saving
    releaseKey(device, 0, Trigger::Closing);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    holdKey(device, 0, Trigger::Closing, SHORT_KEYPRESS_MS);
    CHECK(scenes(device, 0) == Values{SCENE_64});
}

TEST_CASE_METHOD(In2TestFixture, "A scene key that is held at the start does nothing", "[scene]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    image.setScene(0, SceneMode::RecallOrSave, keyIs, SCENE_64);
    In2Device device;
    startScene(device, image, 0, keyIs);
    // The key is held from before the start: a closed contact for the key "closing", else an open one
    pressKey(device, 0, keyIs);
    device.powerUp();
    device.advance(LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    releaseKey(device, 0, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A scene key that is pressed during the start-up delay does nothing", "[scene]")
{
    ParameterImage image;
    image.setScene(0, SceneMode::Recall, Trigger::Closing, SCENE_64);
    In2Device device;
    device.download(image, sceneObjects());
    device.powerUp();

    device.moveContact(0, true); // the start-up delay of the product is 2 s
    device.moveContact(0, false);
    device.advance(DEFAULT_STARTUP_DELAY_S * MILLISECONDS_PER_SECOND);
    CHECK(device.sentCount() == 0);
    CHECK(scenes(device, 0).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A scene and another function of the other channel work together", "[scene]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setScene(1, SceneMode::Recall, Trigger::Closing, SCENE_64);
    In2Device device;
    startScene(device, image, 0, Trigger::Closing);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
    CHECK(scenes(device, 1) == Values{SCENE_64});
    CHECK(scenes(device, 0).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A new download changes a scene input to another function", "[scene]")
{
    ParameterImage sceneImage;
    sceneImage.setScene(0, SceneMode::Recall, Trigger::Closing, SCENE_64);
    ParameterImage switchImage;
    switchImage.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    startScene(device, sceneImage, 0, Trigger::Closing);
    device.moveContact(0, true);
    REQUIRE(scenes(device, 0) == Values{SCENE_64});

    device.stopApplication(); // the download
    switchImage.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(switchImage, sceneObjects());
    device.setContact(0, false);
    device.powerUp();
    device.moveContact(0, true);
    CHECK(scenes(device, 0).empty());
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}
