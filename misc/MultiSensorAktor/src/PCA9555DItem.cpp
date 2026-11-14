/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <sblib/eib/bcu_base.h>
#include <sblib/i2c_master.h>
#include <sblib/digital_pin.h>

#include <PCA9555DItem.h>
#include <DummyPin.h>
#include <ARMPinItem.h>
#include <InputPin.h>
#include <OutputPin.h>
#include <PWMPin.h>

PCA9555DItem::PCA9555DItem(uint8_t firstComIndex, PCA9555DConfig *config, GenericItem* nextItem, uint16_t& objRamPointer) : GenericItem(firstComIndex, nextItem), config(config)
{
    uint8_t* currentConfig = (uint8_t*)config + sizeof(PCA9555DConfig);
    uint8_t nextComObj = firstComIndex;

	outFlag = 0;
	//lockFlag = 0;
	inOutConfig = 0;
	checkTime = 0;
	forceCheckTill = 0;

	for (uint8_t i = 0; i < 16; i++)
	{
		if (config->PinEnabled & (1 << i))
		{
			PCA9555DPinConfig* pinConfig = (PCA9555DPinConfig*)currentConfig;
			switch (pinConfig->Type)
			{
			case PCA9555DPinTypeInput:
				{
					pins[i] = new InputPin(nextComObj, &pinConfig->Input, objRamPointer);
					inOutConfig |= (1 << i);
					if (pinConfig->Input.DebounceTime > checkTime)
					{
						checkTime = pinConfig->Input.DebounceTime;
					}
					if (pinConfig->Input.LongTime > checkTime)
					{
						checkTime = pinConfig->Input.LongTime;
					}
					checkTime += 10;
				}
				break;
			case PCA9555DPinTypeOutput:
				pins[i] = new OutputPin(nextComObj, &pinConfig->Output, objRamPointer);
				break;
			case PCA9555DPinTypePWM:
				{
					PWMPin* pwmPin = new PWMPin(nextComObj, &pinConfig->PWM, this, objRamPointer);
					pins[i] = pwmPin;
				}
				break;
			default:
				pins[i] = new DummyPin();
				inOutConfig |= (1 << i);
				continue;
			}
			comObjects->requestObjectRead(firstComIndex + 2);
			configured = true;

			nextComObj += 4;
			currentConfig += sizeof(PCA9555DPinConfig);
		}
		else
		{
			pins[i] = new DummyPin();
		}
	}

	if (configured)
	{
		initPCA();
		forceCheckTill = millis() + checkTime;
	}

	configLength = currentConfig - (uint8_t*)config;
	comObjCount = nextComObj - firstComIndex;
};

void PCA9555DItem::initPCA()
{
	bool allOk = true;
 	unsigned char tempBytes1[] = { 0x02, (uint8_t)(outFlag), (uint8_t)(outFlag >> 8) };
	if (i2cMaster.writeWithRetry(0x20 | config->Address, tempBytes1, 3) != I2cMasterResult::Ok)
	{
		allOk = false;
	}
	unsigned char tempBytes2[] = { 0x04, 0X00, 0x00 };
	if (i2cMaster.writeWithRetry(0x20 | config->Address, tempBytes2, 3) != I2cMasterResult::Ok)
	{
		allOk = false;
	}
	unsigned char tempBytes3[] = { 0x06, (uint8_t)inOutConfig, (uint8_t)(inOutConfig >> 8) };
	if (i2cMaster.writeWithRetry(0x20 | config->Address, tempBytes3, 3) != I2cMasterResult::Ok)
	{
		allOk = false;
	}

	if (!allOk)
	{
		configured = false;
	}
}

void PCA9555DItem::Loop(uint32_t now, int updatedObjectNo)
{
	if (!configured)
	{
		return;
	}

	uint16_t newState = outFlag;
	for (int i = 0; i < 16; i++)
	{
		if (pins[i] != nullptr)
		{
			newState &= ~(1 << i);
			newState |= pins[i]->GetState(now, updatedObjectNo) << i;
		}
	}
	if (newState != outFlag)
	{
		outFlag = newState;
		uint16_t output = outFlag;
		unsigned char tempBytes1[] = { 0x02, (uint8_t)(output), (uint8_t)(output >> 8) };
		i2cMaster.writeWithRetry(0x20 + config->Address, tempBytes1, 3);
	}

	if (config->IntPin == 99 || (config->IntPin >= 0 && config->IntPin <=32 && !digitalRead(ARMPinItem::PortPins[config->IntPin])))
	{
		forceCheckTill = now + checkTime;
	}

	if (forceCheckTill > now)
	{
		uint16_t inputStatus = 0;
		const uint8_t inputCommand = 0x00;
		if (i2cMaster.writeReadWithRetry(0x20 | config->Address, &inputCommand, 1, (uint8_t*)&inputStatus, 2) != I2cMasterResult::Ok)
		{
			return;
		}

		for (int i = 0; i < 16; i++)
		{
			if (pins[i] != nullptr)
			{
				pins[i]->PutValue(now, inputStatus & (1 << i));
			}
		}
	}
}
