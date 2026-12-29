/*
 *  scene_function.cpp - The function "Scene" of an input: recall a scene, with or without saving it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "scene_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t SCENE_OFFSET = 4;    //!< the scene number, 0 is scene 1
    constexpr uint32_t TRIGGER_OFFSET = 38; //!< the contact change that recalls the scene

    constexpr uint8_t MAIN_TYPE_SCENE = 3;
    constexpr uint8_t SUB_TYPE_RECALL = 0;
    constexpr uint8_t SUB_TYPE_RECALL_BOTH_EDGES = 3;
    constexpr uint8_t SUB_TYPE_RECALL_OR_SAVE = 1;

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    /// The scene number has 6 bit (DPT 17.001), the bit 80h of DPT 18.001 saves the scene
    constexpr uint8_t SCENE_Msk = 0x3F;
    constexpr uint8_t SAVE_Msk = 0x80;

    // Objects of the channel
    constexpr uint8_t OBJECT_SCENE = 2;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void SceneFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                              const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    onClosing = false;
    onOpening = false;
    key.configure(parameters, channel);
    lock.reset();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SCENE)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_RECALL_BOTH_EDGES)
    {
        kind = Kind::Recall;
        onClosing = true;
        onOpening = true;
    }
    else if ((subType == SUB_TYPE_RECALL) && readTrigger(parameters, channel))
    {
        kind = Kind::Recall;
    }
    else if ((subType == SUB_TYPE_RECALL_OR_SAVE) && readTrigger(parameters, channel))
    {
        kind = Kind::RecallOrSave;
    }

    if (kind != Kind::None)
    {
        scene = parameters.channelOctet(channel, SCENE_OFFSET) & SCENE_Msk;
    }
}

bool SceneFunction::readTrigger(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    if ((trigger != TRIGGER_CLOSING) && (trigger != TRIGGER_OPENING))
    {
        return false;
    }
    onClosing = (trigger == TRIGGER_CLOSING);
    onOpening = (trigger == TRIGGER_OPENING);
    return true;
}

void SceneFunction::edge(const Edge input)
{
    if ((kind == Kind::None) || (input == Edge::None))
    {
        return;
    }

    const bool closing = (input == Edge::Closing);
    if (kind == Kind::RecallOrSave)
    {
        edgeOfKey(closing);
        return;
    }

    if (lock.locked() || (closing && !onClosing) || (!closing && !onOpening))
    {
        return;
    }
    send(scene);
}

void SceneFunction::edgeOfKey(const bool closing)
{
    if (closing == onClosing)
    {
        press();
        return;
    }
    release();
}

void SceneFunction::press()
{
    key.release();
    if (lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    key.press();
}

void SceneFunction::release()
{
    if (!key.held())
    {
        return; // a key that was held when the lock began, or a long keypress that saved already
    }
    key.release();
    send(scene);
}

void SceneFunction::poll()
{
    if (kind != Kind::RecallOrSave)
    {
        return;
    }
    if (key.expired())
    {
        key.release(); // the release afterwards sends nothing
        send(static_cast<uint8_t>(scene | SAVE_Msk));
    }
}

void SceneFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void SceneFunction::setLocked(const bool newLocked)
{
    if (lock.set(newLocked) && lock.locked())
    {
        key.release();
    }
}

void SceneFunction::send(const uint8_t value)
{
    comObjects->objectWrite(firstObject + OBJECT_SCENE, value);
}
