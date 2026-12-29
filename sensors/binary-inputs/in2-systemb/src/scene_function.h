/*
 *  scene_function.h - The function "Scene" of an input: recall a scene, with or without saving it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SCENE_FUNCTION_H_
#define IN2_SYSTEMB_SCENE_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Scene" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent. That includes "save scene"
 *          on both contact changes.
 *
 *          Without "save scene" the input recalls its scene as soon as the contact closes, opens or changes. With
 *          "save scene" the key is the contact after the closing (or opening) that the parameters name. A short
 *          keypress, released before the time for the long keypress has passed, recalls the scene when the key is
 *          released. A long keypress saves the scene when the time has passed (the scene number with the bit 80h), the
 *          release afterwards sends nothing. The time of the parameters counts from the debounced contact change.
 *
 *          The object of the scene is object 2 of the channel, object 5 is the lock object (value 1: locked). While
 *          the channel is locked nothing is sent, a key that is held counts as released and acts after it is pressed
 *          again.
 */
class SceneFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the time of the long keypress, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    enum class Kind : uint8_t
    {
        None,        //!< not this function or a setting that is not known: the channel stays silent
        Recall,      //!< recalls the scene with a contact change
        RecallOrSave //!< short keypress recalls the scene, long keypress saves it
    };

    [[nodiscard]] bool readTrigger(const ApplicationParameters& parameters, uint8_t channel);
    void edgeOfKey(bool closing);
    void press();
    void release();
    void send(uint8_t value);
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool onClosing = false; //!< the closing contact recalls, or is the key that is pressed
    bool onOpening = false; //!< the opening contact recalls, or is the key that is pressed
    uint8_t scene = 0;      //!< the scene number as it goes on the bus: 0 is scene 1
    LongKeypress key;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_SCENE_FUNCTION_H_ */
