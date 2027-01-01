# in2-systemb

Push button interface with two, four or six inputs for the RP2350 (Pico 2), a SYSTEM B device (mask 07B0h, without KNX
Secure). It emulates the MDT binary inputs BE-02001.03S, BE-04001.03S and BE-06001.03S: the ETS loads the product
database of that device (application 0476h, version 10h) and the firmware evaluates the parameters the ETS has loaded.
The application is built for the Pico 2 test board only; it uses the sblib `main()` and no MemMapper.

The product database is not part of this repository.

## Identity

| | |
|---|---|
| Manufacturer | 0083h |
| Application | 0476h, version 10h |
| Hardware type (`PID_HARDWARE_TYPE`) | per variant, see below |
| Mask | 07B0h |
| User EEPROM | 4096 octets (`SBLIB_SYSTEMB_USER_EEPROM_SIZE`) |

The constants are in `src/config.h`.

## Variants

The number of inputs is a build setting, `IN2_SYSTEMB_INPUTS` (2, 4 or 6; without it or with another value the
compilation stops). The device type of the parameters, the hardware type and the input pins follow from it and are only
in `config.h`; the CMake file builds one image per variant from the same sources. `in2-systemb_all` builds all of
them. The functions of the channels are the same in every variant, the channels are the pairs 0/1, 2/3 and 4/5, and a
pair never spans two of them (1 and 2 are no pair).

| | 2 inputs | 4 inputs | 6 inputs |
|---|---|---|---|
| Device type in the parameters (offset 2006) | 1 | 2 | 3 |
| Hardware type (`PID_HARDWARE_TYPE`) | `00 83 00 00 04 4D` | `00 83 00 00 04 4E` | `00 83 00 00 04 4F` |
| Model of the product it emulates | BE-02001.03S | BE-04001.03S | BE-06001.03S |
| CMake target and file name | `in2-systemb_pico2tb` | `in4-systemb_pico2tb` | `in6-systemb_pico2tb` |

An image takes only the parameters of its own device type, with another type it stays silent. Channel n starts at
parameter octet 12 + 48 * n and at object 6 * n; the object "In operation" is the same in all variants.

## Pins

| Function | Pin |
|---|---|
| Input 1 | GPIO2 (pull-up, contact to GND) |
| Input 2 | GPIO3 (pull-up, contact to GND) |
| Input 3 (4 and 6 inputs) | GPIO6 (pull-up, contact to GND) |
| Input 4 (4 and 6 inputs) | GPIO7 (pull-up, contact to GND) |
| Input 5 (6 inputs) | GPIO10 (pull-up, contact to GND) |
| Input 6 (6 inputs) | GPIO11 (pull-up, contact to GND) |
| LED output | the pin of the channel that is set to "LED output" (see Behaviour), push-pull, high = driven |
| Run LED | `PIN_RUN`: slow blink while the application runs, fast blink otherwise |

## Memory

The user EEPROM keeps 4096 octets, of which 3071 octets can be allocated. The four tables of the ETS product take, for
`a` group addresses with one association each:

| Table | Octets |
|---|---|
| Group objects (277 descriptors) | 2 + 277 * 2 = 556 |
| Parameters | 2008 |
| Addresses | 2 + 2a |
| Associations | 2 + 4a |

The sum is 556 + 2008 + 4 + 6a = 2568 + 6a octets, so a <= 83: 83 addresses need 3066 of the 3071 octets, 84 would need
3072. The host tests check this limit. A device with six inputs, all 36 channel objects, "In operation" and one address
each loads and runs, also after a new download and a restart.

## Behaviour

- The device sends nothing until the ETS has loaded a valid application: the interface objects 1 to 4 are loaded, the
  parameter segment has at least 2008 octets and the device type (offset 2006) is the one of the variant. After a
  download the parameters are read again.
- After the start-up delay the object "In operation" (ETS object 217) is sent with the value 1, and cyclically if the
  cycle time is set.
- The inputs are debounced (parameter debounce time); the state of the contacts during the start-up delay is followed,
  its changes are not sent.
- Function "Switch" of an input (main type 0), evaluated from the loaded octets and not from the selection in the ETS:
  switching (sends ON or OFF when the contact closes or when it opens) and toggling (when the contact closes, opens or
  with both). The status object (object 2 of the channel) sets the state a toggling input starts from, the status is
  requested at the start if the parameter for it says so. The additional object (object 3) sends the
  same or the opposite value; for toggling on one edge a fixed value. A channel with another function or with a
  setting this firmware does not know stays silent.
- Sending the contact state: a value for the closed and one for the open contact, each can be switched off (the
  additional object sends the same or the opposite value). A send delay (closing, opening or both) holds the contact
  change back, the opposite change within the delay cancels it and sends nothing. Cyclic sending repeats the state the
  bus knows; a contact change does not restart the cycle. After bus power return (after the start-up delay) the state is
  sent if the parameter for the state of the contact says so.
- Lock object (object 6 of the channel, value 1 locks, 0 releases): it always works, the ETS only enables the object and
  stores no parameter for it. Contact changes are not sent while locked, they only change the remembered state of the
  contact, and a running send delay ends with the lock. For sending the contact state the lock octet is the action when
  the lock begins (255: none) and can send the closed or the open state, or stop the cyclic sending while locked. While
  locked the cycle repeats the state the bus knew when the lock began (the state the lock sent, else the last one).
  Nothing is sent when the lock ends; from then on the state of the contact counts and the next cycle sends it.
- Function "Dimming" of one input (main type 1, standard dimming function), evaluated from the loaded octets. A short
  keypress, released before the time for the long keypress has passed, toggles when the key is released: it sends the
  opposite of the state on object 1 of the channel. The state starts as OFF and follows the status object (object 3) and
  what the input sent itself. A long keypress sends one dim command on object 2 when the time has passed (darker or
  brighter, the values of the parameters, ETS 1 and 9) and the stop command (0) when the key is released; the command is
  not repeated while the key is held. The time is the one of the input, 0 takes the basic setting; bit 15 set is
  milliseconds, otherwise seconds, and a time of 0 ms counts as 1 ms. The direction follows the state: OFF dims
  brighter, ON dims opposite to the last time, darker the first time after the start. A key that is held at the start
  does nothing; the parameter for the status at the start also requests the status object. The lock object (object 6 of
  the channel) stops the input: a key that is held counts as released, a dim command that runs is stopped, and a key
  that is held when the lock ends acts only after it is pressed again. With the setting "threshold value" the direction
  follows the status of the dim value (object 4 of the channel) instead: a value below the threshold parameter dims
  brighter, otherwise darker; until the bus sends the status it counts as 0, and the parameter for the status at the
  start requests it as well.
  Two inputs dim as a pair when both channels are set to dimming, the first channel is an even one and the settings are
  "brighter" and "darker" (either way round). The input set to brighter switches ON and dims brighter, the other one
  switches OFF and dims darker. A pair uses the objects, the dim commands and the lock object of the first channel; the
  time for the long keypress is the one of each input. The values of the second channel at the offsets of the dim
  commands do not belong to dimming and are not read. An incomplete pair (the other channel has another function or the
  same direction) stays silent. While one key of a pair dims the other one does nothing, not even when it is released.
- Function "Blinds/Shutter" of one input (main type 2, settings 4, 6, 10 and 11), evaluated from
  the loaded octets. The objects use 0 for up and 1 for down: object 1 of the channel moves the blind, object 2 stops it
  or steps the slats. A short keypress, released before the time for the long keypress has passed, acts when the key is
  released; a long keypress acts when the time has passed. With setting 4 the short keypress steps and the long one
  moves, with setting 6 the other way round. A keypress sends one telegram. The time is read as for dimming.
  Settings 4 and 6 alternate the direction: a move sends the opposite of the state and remembers it. The state starts
  as up, so the first move goes down, and follows the status object (object 3, 1 is down). A step sends the opposite of
  the state too and does not change it, so after a move down the steps open the slats. A key that is held at the
  start does nothing, the parameter for the status at the start requests the status object. The lock object (object 6)
  always works: a key that is held counts as released and acts only after it is pressed again, a move that runs goes on,
  the octet at offset 44 is not read.
  Two inputs move blinds as a pair when both channels are set to blinds, the first channel is an even one and the
  settings are the two directions of the same operating function: 0 and 1 (short keypress steps, long keypress moves),
  2 and 3 (short keypress moves, long keypress steps), either way round; the even setting sends up, the odd one down.
  Move and step both send the direction of the key. A pair uses the objects and the lock object of the first channel;
  the time for the long keypress is the one of each input, and the keys act on their own when they are held at the same
  time. With the "Single Object Control" functions of the ETS no extra code is needed: "short = up/down/stop" loads the
  settings 0 and 1 with a time of 1 ms, so the move is sent as soon as the key is closed; "long = central object" loads
  2 and 3, object 2 then is the central object and gets the same direction. An incomplete pair (the other channel has
  another function or the same direction, or another operating function) stays silent. The settings 4 and 5, 6 and 7
  are no pairs.
  The group control "extra long" belongs to the operating function "long = up/down, short = stop/slats" (settings 4 for
  one input and 0 and 1 for a pair): a key that stays pressed until the time at offset 36 has passed (counted from the
  keypress, 0 means there is none; a pair reads it from its first channel for both inputs) sends the move of that
  keypress once more on object 4, in the same direction. If that time is not above the one of the long keypress, the
  group move follows the move of the long keypress (assumption). Every step of a short keypress also goes on object 5
  (assumption: the product database only says that the group steps and moves the slats). Whether the group is active is
  not in the parameters: the objects 4 and 5 are not linked without it and nothing is sent there. The other operating
  functions do not send on them. "Single Object Control" (the settings 0 and 1 with the time 8001h) shares the octets: it
  has no objects 4 and 5, which then are not linked, so its telegrams stay as they were.
  With "pressed = up/down, released = stop" (settings 10 and 11 for one input, 8 and 9 for a pair) the key moves the
  blind as soon as it is pressed, on object 1, and sends the stop on object 2 when it is released. The stop has the
  direction of the key. The time for the long keypress, the status object and the state are not used: a keypress sends
  two telegrams. With a pair, the other key does nothing while one key moves, not even when it is released. A lock
  that begins while such a key moves stops the move once and a key that is held then counts as released; for the other
  settings the move goes on.
- Function "Scene" of one input (main type 3), evaluated from the loaded octets. The scene number is object 3 of the
  channel (DPT 17.001, or 18.001 with the save bit); the octet of the parameters is the number as it goes on the bus,
  0 is scene 1, 63 is scene 64. Without "save scene" (settings 0 and 3) the input recalls the scene as soon as the
  contact closes, opens or changes. With "save scene" (setting 1) the key is the contact after the closing (or opening)
  the parameters name: a short keypress, released before the time for the long keypress has passed, recalls the scene
  when the key is released, a long keypress sends the scene number with the bit 80h when the time has passed, once, and
  the release afterwards sends nothing. The time is read as for dimming. "Save scene" with both contact changes
  (setting 4) is not known, the channel stays silent. A key that is held at the start does nothing. The lock object
  (object 6 of the channel, value 1 locks) always works: nothing is sent while the channel is locked, a key that is
  held counts as released, and acts after it is pressed again. That a short keypress recalls the scene when it is
  released is an assumption, the product database does not say it.
- Function "Values", subfunction "Send values", of one input (main type 0, settings 29 and 4), evaluated from the
  loaded octets. The value of the input (the field at offset 4) goes on object 1 of the channel when the contact closes
  (setting 29, trigger 1), opens (setting 29, trigger 0) or changes (setting 4). The octet at offset 20 names the type:
  14 is 1 bit, 15 is 2 bit, 16 is 1 octet, 18 and 19 are 2 octets, 20 is 3 octets. The field holds the octets as
  they go on the bus; the firmware converts nothing. At most the octets of the type are read from the field, bits above
  those of a 1 bit and 2 bit type are cleared. The value is written only to a group object of the matching object
  type (1 bit, 2 bit, 1 octet, 2 octets or 3 octets; the size alone does not tell the first three apart),
  any other object is left alone and nothing is sent. The additional object (object 3) sends a second value on the same
  contact change, with a type (offset 23) and value (offset 16) of its own; it needs the time octets 8000h and a type of
  a value. Any other time belongs to the group control and to "Switch/Send values short/long", which use the same
  octets (see below): then object 1 sends as here and the other objects as they say. The lock object (object 6)
  always works: nothing is sent while the channel is locked. A contact that is closed at the start sends nothing.
  Two inputs send values as a pair when the first channel is an even one with the setting 25 and the next channel has
  the setting 26 (the other way round, or any other setting, is no pair). The pair uses all parameters and objects of
  the first channel: the contact change at offset 38 (closing or opening; "closing and opening" is not known for a pair
  and stays silent) counts for both inputs, the first input sends the value at offset 4 with the type at offset 20, the
  second input the value at offset 8 with the type at offset 21, both on object 1. The additional object (object 3)
  sends the value at offset 16 with the type at offset 23 for the first input and the value at offset 12 with the type
  at offset 22 for the second input, with the time octets 8001h or 8000h; the lock object of the first channel stops
  both inputs. An input whose type is no type of a value sends nothing and does not stop the other one. An incomplete
  pair stays silent in both channels. The settings 25 and 26 are also the pair of the function "Switch" with the types
  0 and 1, see below. If both inputs of a pair close in the same pass of the main loop, only the last value goes on
  the bus.
- Function "Switch" of two inputs as a pair (main type 0, settings 25 and 26, evaluated from the loaded octets). The
  first channel is an even one with the setting 25 and the next channel has the setting 26 (the other way round, or any
  other setting, is no pair). The pair uses all parameters, objects and the lock object of the first channel; the
  contact change at offset 38 (closing or opening, "closing and opening" is not known) counts for both inputs. The
  octet at offset 20 is what the first input sends and the octet at offset 21 what the second input sends, both on object
  1 as a bit: the code is the value, 0 is OFF and 1 is ON. If one of the two holds another value, the pair stays
  silent (the types 14 to 20 are those of "Send values"). The additional object (object 3) sends a second value on
  the same contact change, only with the time octets 8001h or 8000h: the first input sends the octet at offset 23, the
  second input the octet at offset 22 (0 is OFF, 1 is ON, 255 sends nothing). Any other time belongs to the group
  control (see below): then object 1 sends as here. An incomplete pair stays silent in both channels. A
  contact that is closed at the start sends nothing.
- Function "Values", subfunction "Toggle values" and scenes, of one input (main type 0, setting 1 without and 3 with the
  long keypress), evaluated from the loaded octets. The octet at offset 2 is the number of values minus 1 (2 to 4
  values), the octet at offset 33 the type of all values: 1 is 2 bit, 2 is 1 octet, 10 is a scene (1 octet), 4 is DPT 9,
  5 is DPT 7 and 6 is 3 octets (RGB or HSV); any other number or type stays silent. The values are the fields at the
  offsets 4, 8, 12 and 16, as they go on the bus. Every keypress sends the next value on object 1; after the last value
  the first one follows (the bit 0 of the octet at offset 45 is 1, overrun) or the last one is sent again (0, limit
  stop). The first keypress after the start sends the first value (assumption). The contact change at offset 38 is the
  contact that presses the key, 1 closing and 0 opening; any other value stays silent. Without the long keypress the
  key acts when it is pressed. With it, a short keypress acts when the key is released (assumption) and a long keypress
  when the time at offset 36 has passed, once; the release afterwards sends nothing. The action of the long keypress is
  the octet at offset 23: 4 to 7 send the value 1 to 4 (only as far as the list has it), 13 sends the last value if the
  first one was sent last and else the first one, 0 sends the value 0 of the type, 24 and 25 send OFF or ON on object 3
  (1 bit), and 26 saves the scene: it sends the scene that was sent last with the bit 80h (nothing before the first
  keypress, assumption). The actions 4 to 7 and 13 move the place in the list, the actions 0, 24, 25 and 26 leave it
  (assumption); any other action sends nothing. The types 1 octet, DPT 9 and DPT 7 have a status object (object 2):
  an object value that equals one of the values sets the place to the first such value, any other value makes the
  place unknown like after the start (assumption); the parameter for the status at the start requests it, as for
  toggling. The values go only on an object of the matching object type, as for "Send values". The lock object
  (object 6) always works: nothing is sent while the channel is locked, a key that is held counts as released and acts
  after it is pressed again, the status object is followed while locked. A key that is held at the start does nothing.
  The "delay between switch-overs" of the scenes (offset 30) is not evaluated, its meaning is not known.
  Two inputs toggle as a pair when they have the settings 22 and 21 (without the long keypress) or 20 and 19 (with
  it), either way round; 22 and 20 send the next value, 21 and 19 the previous one. A pair uses the parameters, the
  objects, the lock and one place in the list of the first channel, also the contact change and the time for the long
  keypress. "Next" goes up and "previous" down; at both ends the overrun or the limit stop of the octet at offset 45
  counts. With an unknown place "next" sends the first value and "previous" the last one, with the limit stop at the
  ends as with the overrun (assumption). The input with the setting 19 takes the action of the long keypress from the
  octet at offset 22 and the input with the setting 20 from the octet at offset 23 (the texts "1. input" and "2. input"
  in the product database say so). The other settings, the status object and the lock are as for one input. An
  incomplete pair, and a pair of 22 with 19 or 20 with 21, stays silent in both channels.
- Function "Values", subfunction "Shift value", of two inputs as a pair (main type 5, evaluated from the loaded
  octets). The first channel is an even one with the setting 1 and the next channel has the setting 0 (the other way
  round is no pair); the object type at offset 33 is 2 (1 octet; assumption: the product database fixes it). The pair
  uses the parameters, the objects and the lock object of the first channel: the step (offset 4), the lower limit
  (offset 12), the upper limit (offset 16) and the contact change at offset 38 (1 closing, 0 opening, any other value
  stays silent). The first input moves one value of 1 octet up, the second one down. Every keypress moves the value by
  a step at once, limits it to the lower and the upper limit and sends it on object 1; the value never leaves the
  octet. At a limit the limit is sent again (assumption). The value starts as the lower limit (assumption); the status
  object (object 4) sets it, also to a value outside of the limits, and the next step brings it back between them.
  The parameter for the status at the start requests the status object, once. If the bits for the timers (octet at
  offset 32, bits 6 and 7) are both set, a key that is held sends the next step every time of the octets at offset 30
  (coded as the time for the long keypress), until the limit is sent or the key is released; if they are not both set,
  there is no repetition. A step of 0 and a lower limit above the upper one stay silent. The value goes only on an
  object of 1 octet. The
  lock object (object 6) always works: nothing is sent while the channel is locked, a repetition ends, the status
  object is followed while locked. A key that is held at the start does nothing. If both keys close in the same pass
  of the main loop, only the last value goes on the bus.
- Function "Dimming", subfunction "dimming with steps", of one input (main type 5 with the setting 1, evaluated from
  the loaded octets). It is every channel with the setting 1 except the first input of a "Shift value" pair: an even
  channel whose next channel has the setting 0 stays that pair; the next channel with the setting 1 is this function
  too, and so is a channel whose partner is set to another function. Each channel has its own value and sends it on
  object 5 (1 octet) with the step (offset 4), the lower limit (offset 12) and the upper limit (offset 16); the status
  is object 4, the lock object 6. A step of 0, a lower limit that is not below the upper one and an object type other
  than 2 (1 octet) at offset 33 stay silent; a value goes only on an object of 1 octet. The contact that closes presses
  the key and the contact that opens releases it; the offset 38 is not offered by the ETS and is not read, as for
  dimming. A short keypress, released before the time for the long keypress (offset 30, coded as for the other
  functions) has passed, toggles when the key is released: above the lower limit it sends the lower limit, otherwise
  the upper limit. A long keypress sends a step when the time has passed and again after the same time, as long as the
  key is held; every step sends the new value, it never leaves the octet and stops at the limit, which is sent once,
  and the repetition ends there (assumption: the ETS offers no time for the repetition, so the time for the long
  keypress is used). Releasing the key after a long keypress sends nothing. The direction is brighter at the lower
  limit and darker at the upper limit; between them it is the opposite of the last long keypress, darker the first time
  after the start (assumption). A short keypress does not change it. The value starts as the lower limit; the status
  object sets it, also to a value outside of the limits, and the next step brings it back between them. While the key
  is held the status does not change the value (assumption), so values of the actuator on the way do not shift the
  steps. The parameter for the status at the start requests the status object, once. The lock object always works:
  nothing is sent while the channel is locked, a key that is held counts as released and acts only after it is pressed
  again, and the status is followed while locked. A key that is held at the start does nothing.
- Function "Values", subfunction "Tap several times", of one input (main type 0, setting 27 for one object and 28 for
  an object each), evaluated from the loaded octets. The octet at offset 2 is the most keypresses minus 1 (2 or 3
  keypresses; any other number stays silent). The contact change at offset 38 is the contact that presses the key, 1
  closing and 0 opening; any other value stays silent. The keypresses are counted as long as the next one follows
  within the maximum time between two keypresses (offset 36, coded as the time for the long keypress); the time begins
  again with every keypress that is counted, and a keypress exactly when the time ends is the first of a new count. The
  number is sent once, when the time has passed or, with the most keypresses, at once (assumption). The value for 1, 2
  and 3 keypresses is the field at the offset 4, 8 and 12 (as it goes on the bus); with setting 27 all of them go on
  object 1 with the type at offset 20, with setting 28 on the objects 1, 2 and 3 with the types at the offsets 20, 21
  and 22. A number of keypresses without a type of a value sends nothing. If the octet at offset 23 is a type of a value
  (14 to 20), a long keypress sends the value of the field at offset 16 with this type on object 4 when the time at
  offset 30 has passed; the keypresses counted before are dropped (assumption) and the release afterwards sends
  nothing. A keypress then counts when the key is released, else when the contact makes it pressed. If the maximum time
  ends while the key is held, the result is decided when the key is released (that keypress counts as well) or by the
  long keypress (assumption). The lock object (object 6) always works: nothing is sent while the channel is locked,
  the counted keypresses are dropped and a key that is held counts as released. A key that is held at the start does
  nothing.
- Function "Values", subfunction "Send values by state", of one input (main type 0, settings 5, 8, 9 and 10 with the
  types of a value at the offsets 20 and 21), evaluated from the loaded octets. The closed contact sends the value at
  offset 8 with the type at offset 21, the open contact the value at offset 4 with the type at offset 20, both on object
  1. Both types must be types of a value, else the input stays silent. The send delay (offset 36, seconds), the cycle
  (offset 30 with the bit for cyclic sending) and the action after bus power return (offset 32) are the same as for
  sending the contact state of the function "Switch" and use the same code; there is no additional object. The lock
  object (object 6) always works; the octet at offset 44 is not read, the ETS does not offer it here, and the input
  behaves as "Switch" with the octet 255: nothing is sent when the lock begins, contact changes are not sent while
  locked, the cycle goes on and repeats the state the bus knew when the lock began, and nothing is sent when the lock
  ends.
- Function "Switch/Send values short/long" of one input (main type 0, settings 7 and 29), evaluated from the loaded
  octets. The key is the contact after the contact change at offset 38 (1 closing, 0 opening; any other value, also
  "closing and opening", leaves the channel silent). A short keypress sends its action on object 1 of the channel,
  a long one, held for the time at offset 30 (time as for dimming), sends its action once on object 3. An action is
  named by a code: offset 20 for the short and offset 23 for the long keypress; 0 and 1 send OFF and ON (1 bit), 2
  toggles (1 bit, status objects 2 and 4, one state for the short and one for the long keypress), 15, 16, 18, 19 and 20
  send the value of that type from the field at offset 4 (short) or 16 (long), as for "Send values", and 255 sends
  nothing. A value only goes on an object of the matching object type. With the setting 7 ("do not send short
  button") a short keypress acts when the key is released, a long one when the time has passed, and the release
  after it sends nothing; if the long action is 255, the short action is sent when the key is released, however long
  it was held (assumption: the ETS offers no time then and loads 0000h; a code that is not known, or a value that does
  not fit the object, still counts as a long action and sends nothing after a keypress that is too long).
  With the setting 29 ("send short button") the short action is sent when the key is pressed and the long one in
  addition when the time has passed. The status of toggling is requested at the start like for "Switch". The lock
  object (object 6) stops the input: nothing is sent, a key that is held counts as released and acts after it is
  pressed again; the status objects are followed. A key that is held at the start does nothing. The octets decide, not
  the selection of the ETS: the setting 29 belongs to this function if the short code is 0, 1 or 255, or the short
  and the long code are both codes of this function (2, 15, 16, 18, 19, 20 for the short and 0, 1, 2, 15 to 20 for the
  long keypress); the time octets 8000h always mean the additional object of "Switch" and "Send values".
  Two inputs do this as a pair with the settings 23 and 24 ("do not send short button") or 25 and 26 ("send short
  button"; the first channel is an even one, 23 with 26 and the like are no pair and stay silent). The pair uses the
  parameters, objects and the lock object of the first channel, as "Switch" of a pair does: the first input has its
  codes at the offsets 20 (short) and 23 (long) with the values at 4 and 16, the second input at the offsets 21 and 22
  with the values at 8 and 12. Code 255 for the long keypress of an input means that this input sends no long
  keypress. With the settings 23 and 24, if both long codes (offsets 22 and 23) are 255, both inputs send the short
  action when the key is released, however long it was held (assumption); if only one of them is 255, that input sends
  nothing after a keypress that is too long. Each input runs its own time; the keys act on their own when both are
  held. The inputs toggle the same states, one for the short and one for the long keypress (assumption); the status
  object of a state is asked for at the start and taken if either input toggles it, also if only the second input does.
  For the settings 25 and 26 the octets decide: the pair belongs to this function unless it is "Switch" of a pair (the
  codes 0 and 1 for the short and 0, 1 and 255 for the long keypress) or "Send values" of a pair (types of a value for
  the short and 4, 5 and 255 for the long keypress), or its time octets are 8000h or 8001h.
- The group control ("innovative group control") of "Switch" and "Send values", of one input (setting 29) and of a
  pair (settings 25 and 26), with a long keypress time other than the time octets 8000h (8001h for a pair), which still
  mean the additional object. The value of the input goes on object 1 at once when the contact change at offset 38
  presses the key, as before. If the key stays pressed, the group "long" follows when the time at offset 30 has passed
  (object 3) and the group "extra long" when the time at offset 36 has passed (object 5); both times count from the
  keypress, each stage sends once per keypress, the release sends nothing. 0 at offset 36 means there is no extra long
  keypress, and a time that is not above the one at offset 30 sends the stage at its own time, the long one first
  within one pass of the main loop (assumption). One input: the code 4 at offset 23 sends the value that object 1
  sent (when toggling, the value it toggled to; assumption), the code 4 at offset 34 does the same for the extra long
  keypress, and only together with the code at offset 23. A pair "Switch": offset 23 and 34 are the codes of the first
  input and offset 22 and 35 those of the second one, each 0 (OFF), 1 (ON) or 255 (nothing). A pair "Send values":
  the codes 4 and 5 send the value of the first and of the second input, 255 sends nothing. A value only goes on an
  object of the matching object type. Octets that no group uses hold what the ETS wrote before: the objects 3 and 5 are
  then not linked and nothing is sent. The lock object stops the group like any input: a key that is held counts as
  released, the open stages are dropped and the key acts after it is pressed again. No group control is known for the
  settings with both contact changes.
- Function "Sequence" of one input (main type 0, setting 6, evaluated from the loaded octets): one keypress sends up to
  four values one after another. The parameter "Send value when" (octet 38) names the contact change that starts it:
  closing (1), opening (0) or both (2); any other value, and a channel without an active step, stay silent. Step n (1
  to 4) sends its value on object n of the channel (ETS objects 1 to 4); it has the octets of the type (20 to 23, the
  types of "Send values"), of the value (4, 8, 12 and 16) and of the delay (16 bit at 40, 42, 28 and 26). The delay is
  in seconds from 0 to 65535, without the bit 15 for milliseconds of the other times. No octet says whether a step is
  active: a step whose type octet keeps the default (4, 1, 0 or 255) is no value and is skipped together with its
  delay. Each delay counts from the telegram of the previous active step, the first one from the contact change
  (assumption: the defaults 0, 10, 1 and 1 s only then make a rising sequence). A delay of 0 sends at once, so several
  steps go out in the same pass of the main loop: they are written in the order of the steps, but the sblib sends the
  objects that wait in a ring, from the object behind the one it looked at last; on the bus the order follows the step
  numbers, begins at any step and wraps (for example 3, 4, 1, 2). A step whose object has another size than
  its type sends no telegram; the delays still count. A contact change that starts the sequence while it runs begins it
  again and drops the steps of the old run that are not sent (assumption); with "both" the release does so too. The
  other contact change does nothing with the settings 0 and 1. The lock object (object 6 of the channel, value 1
  locks) ends a run that is going on, a contact change does nothing while locked, and nothing is sent when the lock
  ends (assumption). A restart and a new download end a run. The setting 6 belongs to no other function of main type
  0, so no other function sends for such a channel.
- Function "Counting" of an input (main type 4, setting 0), evaluated from the loaded octets. Every contact change that
  octet 38 names is one impulse: closing (1), opening (0), or both (2, every change counts). The impulses are counted
  from the moment the parameters are read, also during the start-up delay, and nothing is sent before the delay is
  over (assumption). The input has its own debounce time (octet 39) that replaces the general one; the logics see the
  contact with this time. The impulses are one 64 bit number of the function; the count is kept over a power failure, a
  restart and a download (see "Keeping the count").
  - 1 bit counter (octet 33 = 0, object 1 of the channel). Every N impulses (octet 28) the object is sent: with the
    threshold 1 (octet 10) ON ("pulse telegram"), with any other threshold ON if more impulses than the threshold
    have been counted ("more than", not "from"), else OFF. The only difference between the pulse telegram and the simple
    counter is the threshold 1 in the memory, so a simple counter with the threshold 1 behaves like the pulse telegram
    (assumption). Between two telegrams the object holds the current state and can be read.
  - Meter reading (object 1 of the channel, the octet 33 names the type: 2 is 1 octet (DPT 5.005), 14 and 5 are 2
    octets unsigned and signed, 4 is DPT 9, 13 and 8 are 4 octets unsigned and signed, 9 is DPT 14): impulses *
    multiplier / (impulses per unit * divisor), with the multiplier at octet 8, the divisor at octet 10 (both 16 bit)
    and the impulses per unit at octet 4 (32 bit). Whole number types cut off what is behind the point, DPT 9 rounds
    the exact value once to the 11 bit mantissa (half up; below 20.48 that is to hundredths), DPT 14 keeps the
    fraction. The impulses are a 64 bit number and the products of the parameters are calculated wider, so nothing
    overflows and no rounding adds up. A value that does not fit the type is the greatest value of the type (the least
    one for a negative number); for DPT 9 that is 7FFEh, as 7FFFh means "invalid"; the count goes on
    (assumption). `floatToDpt9()` of the library is not used for this: it cuts off instead of rounding and turns
    its upper limit into 7FFFh. The object is sent every N impulses (octet 28); between two telegrams it holds the
    current reading and can be read.
  - A telegram on object 1 (not with 1 bit) sets the reading: the count becomes the number of impulses that reads as
    the value (the fewest for a whole number type, the nearest one for DPT 9 and DPT 14, so a fraction of less than an
    impulse is lost) and counting to N begins again (assumption). Nothing is sent. Negative values are accepted by the
    types with a sign. A value that is not a number (NaN, infinite, DPT 9 7FFFh) or too big for the calculation is
    dropped and the object shows the count again.
  - Cyclic sending (octet 32 bits 6 and 7 both set, seconds at octet 30, 16 bit): sends the reading, for the 1 bit
    counter its state, every cycle from the end of the start-up delay, independent of N. Not with the threshold 1, as
    that is the pulse telegram. While locked the cycle runs and sends nothing.
  - Momentary value (power, flow; object 2 of the channel, with a meter reading only): octet 12 names the type like
    octet 33, 0 is none. The value is the impulses per hour * multiplier (octet 16) / (impulses per unit * divisor
    (octet 18)), calculated every refresh time (octet 40, seconds), as these rules (assumptions where the manual of the
    former series says nothing; it calculates with every impulse and sends at most once a minute, and reads a value
    as 0 when the impulses are more than 10 minutes apart):
    - with impulses in the window: their number divided by the time from the last impulse before the window to the last
      impulse in the window. The first impulse after the start has none before it, so the value is 0 until the second;
    - without impulses: the value falls to at most "one impulse in the time since the last one"; when the last impulse
      is more than 10 minutes back it is 0 and the reference is forgotten: the next impulse counts like the first one
      after the start, the value stays 0 until the second (this also covers a pause of more than 49 days, which a
      32 bit millisecond counter cannot measure). Impulses in one window further apart than 10 minutes (octet 40)
      are calculated as before;
    - it is sent when it differs from the value sent last by at least the percentage of octet 42, measured from the
      value sent last (from 0: every change), and by the cyclic sending of the counter;
    - the object always holds the value of the last calculation and can be read. Setting and resetting the meter
      reading do not change it. The lock only stops sending. The times are differences of `millis()`, so its overflow
      changes nothing.
    A type that is not known, a multiplier, a divisor or a refresh time of 0 silences only the momentary value; a group
    object of another type than needed gets no value and sends nothing.
  - Object 3 (reset, value 1) sets the count to 0 and starts counting to N again (assumption); it sends nothing, a 0
    does nothing.
  - Lock object (object 6): while locked the impulses are counted and the reset works, but nothing is sent; after the
    release nothing follows at once, the next N-th impulse sends (assumption).
  - Silent are an unknown code in octet 3, 33 or 38 and the value 0 in N, in the impulses per unit (octet 4, 32 bit), in
    the multiplier (octet 8) or, not with 1 bit, in the divisor (octet 10). A group object of another type than
    the setting needs gets no value and sends nothing. Another channel goes on.
- The eight logics (one `LogicFunction` instance each) combine the contacts of the device and two external objects
  with AND or OR (octets 1580 + 51 * n and 1615 + 53 * n, objects 192 + 3 * n to 194 + 3 * n, ETS numbers 193 to 216;
  logic n counts from 0). They know nothing of the functions of the channels: the debounced contact counts whether
  its channel is off, switches, is locked or belongs to a pair (assumption). Inputs that are off do not count; a
  contact is "closed = 1" or "closed = 0", an external object normal or inverted. The contacts A to F lie on the
  octets +3 to +8 of a logic; a device with 4 inputs counts A to D, one with 6 inputs A to F. The octets above are not
  read and do not disturb the logic, also with a code that is not known. The preallocation of an
  external object (0, or 1 with the codes 129 and 130) is the value of the object before the inversion. "Invert
  output" turns the result round. Every evaluation, by a contact, a telegram on an external object or the start,
  runs through `LogicFunction::evaluate()`; contacts that change in the same pass of the main loop are evaluated
  once. A telegram on an external object that is an input is evaluated alone.
  - Sending condition (octet 1580 + 51 * n + 1) and 1 bit output: 0 sends nothing, 1 sends with every telegram on an
    active external object and every change of an active contact, also if the result stays, 2 when the result changes,
    5 and 6 when it changes to 0 or to 1. The output sends the value of octets 1988 + 2 * n (for the result 0) and
    + 1 (for the result 1), not the result: "send value when the contact closes" is AND with one input, the
    condition 6 and the value 0 or 1. Of a value only the lowest bit counts. Without sending the logic writes its
    output object only with the condition 0 (after every evaluation) and at the start (conditions 0, 1, 2, 5, 6), and
    then the value for the result, not the result. With 1, 2, 5 and 6 only sending writes it afterwards, so the object
    holds the value that was sent last (assumption, so that a telegram that is waiting is not changed). Two telegrams
    shortly one after the other can merge into one with the newest value (sblib). An output that is not a 1 bit
    object (the descriptor of the group object table says it, the parameters do not) gets nothing and sends nothing.
  - Sending condition 3 (scene, value, forced control) goes with an output that is a 2 bit object (forced control) or a
    1 octet object (scene number or value): the descriptor of the object says which, not the parameters. When the
    result changes from 0 to 1 the output sends the value of the octet for the result 1 (assumption: the ETS does not
    say so); nothing else is sent and the object is written only when it sends, so a result that stays 1 sends no
    second telegram. The octet goes out as it is (scene 1 is 0, scene 64 is 63), of a 2 bit value the lower bits count.
    "Invert output" is not read here, the ETS does not offer it. The conditions 0, 1, 2, 5 and 6 need a 1 bit
    object, the condition 3 a 2 bit or 1 octet one; with another object type, or with a descriptor that does not
    fit, nothing is sent or written.
  - Start: when the start-up delay is over the first result is formed from the contacts and the external objects; it
    is not sent, also if it is 1 (assumption). Telegrams on external objects during the start-up delay replace the
    preallocation and send nothing. After a download everything begins again.
  - Request at the start: if bit 7 (`01h`) of octet 2004 is set ("input values for logic"), every active external
    object of every active logic is read once from the bus after the first result. An answer acts like a telegram on
    the object (it sends with the sending condition 1 even if the result stays); without an answer the preallocation
    counts. Inputs and logics that are off or silent are not read. Bit 6 (`02h`) is the request of the status
    objects of toggling; the two bits are independent.
  - A logic stays silent (sends nothing, writes nothing): if the operation is not 0 (OR) or 1 (AND), the sending
    condition or the setting of one of its contacts (2, 4 or 6) or of its two external objects is not known, or no
    input is active (assumption). A silent logic does not disturb the others.
  - If the output sends on a group address that is also linked to one of its own external objects, the sblib passes
    its telegram on to every other object of that address when it is sent (`ComObjectsSYSTEMB::processAssociation()`
    skips only the sending object), so the external object evaluates it like a telegram from the bus.

- "LED output" (`LedFunction`): the pin of the channel drives an LED that shows the value of a 1 bit object. The
  function is chosen if octet 0 of the channel is 1 and octet 1 is 255; octet 1 = 255 alone stays silent as before
  (octet 0 is 0 with every other function).

  | Octet | ETS text | Codes |
  |---|---|---|
  | 4 | Output active at | 0: the LED is driven at the value 1, 1: at the value 0 |
  | 8 | LED behaviour | 0: steady, 1: blinking, 2: pulse 0.5 s |
  | 12 | Behaviour on undefined object state | 0: off, 1: short flashing pulse |

  - The object is the object 0 of the channel (1 bit, receive only). The channel never sends, not even a read
    request, and has no lock object (octet 44 is not looked at). With an object that is not a 1 bit object the LED
    stays off, and so it does with a code at octet 4, 8 or 12 that is not known.
  - Steady: on as long as the value drives the LED, else off. Blinking: 500 ms on and 500 ms off, beginning with "on"
    (assumption); a telegram with the state the LED already has does not disturb the rhythm (assumption). Pulse: 500 ms
    on, then off; every telegram that drives the LED starts the pulse again, also with the same value (assumption), and
    a telegram that does not drive it ends the pulse at once.
  - The value is undefined after the start and after every download. With "short flashing pulse" the LED is on for
    50 ms every 2 s from the start of the application (assumption); the first telegram ends this, also if it does not
    drive the LED. The start-up delay does not hold the LED back: a telegram acts at once (assumption).
  - The channel has no contact: it gives no edges and counts as an open contact for the logics (assumption), the
    counter and the start of the other functions. A pair whose other input is an LED output is an incomplete pair.
  - Open: the product database has a second, hidden parameter on octet 12 with the value 1. Which of the two wins
    when the ETS loads them is not known before the test on the device; the firmware evaluates the octet as it is
    loaded.
  - Connection: a driven LED is the high level of the push-pull pin (GPIO of the channel, see Pins), the LED sits
    between the pin and GND with a series resistor. The MDT device has the resistor built in, the test board has not:
    add one. **Warning:** a contact to GND on a channel that is set to "LED output" short-circuits the output.
  - The pin becomes an output only when the function is chosen and the parameters are valid, and at the low level at
    once, so the LED does not flash. When a download gives the channel another function it is an input with pull-up
    again. While the application does not run (`stop()`, a download) the LED is off.

## Counter journal

The counts of the counting inputs go into a journal of their own in the flash (see "Counting" under Behaviour). It is
the front of the persistent storage of the sblib: from `__sblib_storage_start` up to the region of the user EEPROM
(`eepromStoreRegion().start`), at present three flash sectors of 4 KiB. The application checks the limit when it
starts; with less than two sectors it counts on without saving. The last five sectors (user EEPROM, `EepromPageStore`)
are never touched. The function `counterJournalRegion()` gives the area; the host tests define their own for the
emulated flash.

- One entry is one flash page of 256 octets: identification, format version, length, a running number (32 bit), the
  data and a CRC-32 over all of it. The data are the values of six channels (64 bit impulses and 32 bit impulses since
  the last sending), so all three variants have one format.
- Entries are appended page by page through the region and round again, 48 entries per round with three sectors. A
  sector is erased only when the next entry needs it, and never the sector of the newest valid entry. An entry is
  programmed only into a blank page. The erase and the programming are two steps in different passes of the main loop.
- At the start the valid entry with the highest running number counts. Torn entries and foreign content (another
  program used the area) are passed over.
- If an erase or a programming fails, the next page or the next sector is tried, at most once round the region for one
  saving; then the saving is given up until the next time. The counter keeps counting.
- After a power failure at any point the new or the previous data is read (host tests cut the power in front of and
  inside every flash operation of more than two rounds).
- The erase of a sector takes about 36 ms with interrupts disabled (measured values of the sblib: 37.9 to 39.4 ms): a
  telegram or an impulse shorter than about 40 ms that arrives in this time can be lost. The journal erases a sector
  once in 16 savings.


### Keeping the count

The count of every counting input (the impulses and the impulses since the object was sent last) is kept over a power
failure, a restart of the firmware and a new download. Only the object "reset" (value 1) clears it, a telegram on the
meter reading sets it, as before. The counts live outside of the counting functions, so a download does not touch
them.

- The impulses are kept, not the converted value (assumption): a download that changes the impulses per unit, the
  multiplier, the divisor or the type of the object converts the count again. If the impulses since the last sending
  are not below N after a download, they begin at 0. The momentary value is not kept.
- A channel that does not count any more (another function, a wrong setting) keeps its old count; when it counts again
  it goes on there (assumption). The Master Reset does not clear the counts (assumption): only the object does.
- After the start and after a download the reading is in the object at once and can be read; nothing is sent because of
  it.
- The behaviour follows the counter memory of the predecessor series of the reference device, which restores the counts
  after a bus voltage failure and after a new programming and clears them only by the reset object (assumption for the
  details above).

When the counts are saved (only if a value changed):

- at the latest 5 minutes after the first change that is not saved (assumption); 1 minute after a reset or a setting by
  the bus and after a download (assumption). The time also protects the flash from a flood of telegrams.
- at once before every restart of the firmware (`UsrCallbackType::reset`, also after a download). If that fails, the
  device restarts anyway.
- When a saving is due it waits for the next counted impulse, at most 10 s: the erase of a sector blocks the fewest
  right after an impulse. It also waits until the bus is at rest (`Bus::idle()`) and no connection is open, for
  every flash step. That does not delay it without end: the minute counts for the whole saving, after it the steps
  that are left follow without waiting. Every flash step runs with the bus paused (`Bus::pause()`, `Bus::resume()`),
  also with a quiet bus, as the flash of the user EEPROM does. The application assumes that nothing else pauses the
  bus in the main loop, as `resume()` ends any pause.
- While a download runs the values stay in the RAM, the times go on afterwards. Nothing is saved from an interrupt.

What a power failure costs: the test board does not measure the bus voltage (`PIN_VBUS` is `GPIO_NC`), a failure comes
without warning. The impulses since the last saving are lost, at most about 6 minutes of them (5 minutes, the wait for
an impulse of 10 s and the wait for the bus of up to 1 minute).

A restart that does not go through `BcuDefault::softSystemReset()` saves nothing first: a power failure, the
watchdog, `fatalError()` and `BcuDefault::end()` (`UsrCallbackType::bcu_end`, to which the application does not
react). The impulses since the last saving are lost there too, as after a power failure.

Wear of the flash: a round of three sectors holds 48 entries, each sector is erased once per round. With a change
that never stops, one saving every 5 minutes, a round takes 4 hours; with 100,000 erase cycles per sector (assumed) that
is about 45 years. A reset or a setting by the bus every minute (the shortest time) would take 48 minutes per round and
still about 9 years.

While a sector is erased (about 36 ms, interrupts disabled) an impulse shorter than about 40 ms can be lost; the bus is
paused for the flash steps, and the pause begins between two frames, so no frame is cut; a telegram that arrives in
that time is not acknowledged and the sender repeats it. The saving waits for an impulse and a quiet bus to make this
rare; it erases once in 16 savings. The programming of a page takes about 0.75 ms.

Assumption: the application uses no `MemMapper`, so nothing else lies in the front of the persistent storage; the
library examples put a `MemMapper` there, and one in this application would overlap the journal.

## Build

```
cmake --preset rp2350-pico2
cmake --build --preset debug-rp2350-pico2
cmake --build --preset release-rp2350-pico2
```

`PICO_SDK_PATH` points to the Pico SDK 2.2.0, `ARM_TOOLCHAIN_PATH` or `MCUXPRESSO_TOOLCHAIN_PATH` to the
arm-none-eabi toolchain. The output of each variant is
`cmake-build/rp2350-pico2/<config>/in<n>-systemb_pico2tb_v<version>.elf` (`<n>` is 2, 4 or 6), `.bin`, `.hex` and
`.map`. Host tests: `tests/sensors/binary-input/in2-systemb-test` (the suite for two inputs and a small program for
each of the other variants).

## Scope and known gaps

Done: start-up, the object "In operation", the function "Switch" (switching, toggling, sending the contact state
with delay, cycle and the action after bus power return, and switching as a pair) with additional object and lock
object, and the functions "Dimming" and "Blinds/Shutter" (one input and two inputs as a pair), the function "Scene" of
one input, and the function "Values" with "Send values" (one input and two inputs as a pair), "Send values by
state" (one input), "Toggle values" (one input and two inputs as a pair), "Shift value" (two inputs as a pair) and
"Tap several times" (one input), "Dimming" with steps (one input), and "Switch/Send values short/long" (one input
and two inputs as a pair), and the counter of "Counting" (one input: 1 bit, or meter reading with a momentary value).
The group control with the long and the extra long keypress of "Switch" and "Send values" works for one input and for
a pair.
The eight logics work with the contacts of the device (2, 4 or 6) and two external objects each.
The function "Sequence" sends up to four values one after another for one input.
The function "LED output" drives an LED on the pin of a channel.

Not supported, the channel stays silent or the setting has no effect:

- if two keys of a blinds pair send a telegram on the same object in the same pass of the main loop, only the last
  value goes on the bus;
- a dim command that runs is not stopped when a download ends the application;
- "Scene" with the setting "save scene" for both contact changes: its behaviour is not known;
- if two keys of a pair of values close in the same pass of the main loop, only the last value goes on the bus;
- the ECO mode (a global parameter);
- the inputs of devices with more than 6 channels (contacts G to P of the logics).

The firmware evaluates the loaded octets. Where the product database only names codes, the behaviour is a reading of
what the ETS shows: the value 1 of the lock object locks, the cycle of the object "In operation" runs if its cycle
time is not 0, an edge does not restart cyclic sending, and the additional object of toggling on one edge sends a fixed
value. The group object table the ETS loads decides which objects communicate; "In operation" sends only if the table
enables its communication flag.
