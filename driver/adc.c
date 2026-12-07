/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

/* PY32F071 implementation of the CEC ADC API.
 *
 * The original CEC driver poked the DP32G030 SARADC register block, which does
 * not exist on the PY32.  The functions below map the same API onto the PY32
 * ADC1 through the LL driver.  ADC1 itself (clock, resolution, calibration) is
 * set up once by BOARD_ADC_Init().
 */

#include "adc.h"

#include "py32f071_ll_adc.h"
#include "py32f071_ll_bus.h"

uint8_t ADC_GetChannelNumber(ADC_CH_MASK Mask)
{
    uint8_t i;
    for (i = 0; i < 16; i++)
    {
        if (Mask & (1U << i))
            return i;
    }
    return 0;
}

void ADC_Disable(void)
{
    LL_ADC_Disable(ADC1);
}

void ADC_Enable(void)
{
    LL_ADC_Enable(ADC1);
}

void ADC_SoftReset(void)
{
    /* No soft-reset register on the PY32; the ADC is re-initialised by
     * BOARD_ADC_Init() at boot. */
}

uint32_t ADC_GetClockConfig(void)
{
    return 0;
}

void ADC_Configure(ADC_Config_t *pAdc)
{
    (void)pAdc;
}

void ADC_Start(void)
{
    LL_ADC_REG_StartConversionSWStart(ADC1);
}

bool ADC_CheckEndOfConversion(ADC_CH_MASK Mask)
{
    (void)Mask;
    return LL_ADC_IsActiveFlag_EOS(ADC1) != 0U;
}

static uint32_t ADC_LL_Channel(uint8_t Channel)
{
    switch (Channel)
    {
        case 0:  return LL_ADC_CHANNEL_0;
        case 1:  return LL_ADC_CHANNEL_1;
        case 2:  return LL_ADC_CHANNEL_2;
        case 3:  return LL_ADC_CHANNEL_3;
        case 4:  return LL_ADC_CHANNEL_4;
        case 5:  return LL_ADC_CHANNEL_5;
        case 6:  return LL_ADC_CHANNEL_6;
        case 7:  return LL_ADC_CHANNEL_7;
        case 8:  return LL_ADC_CHANNEL_8;
        case 9:  return LL_ADC_CHANNEL_9;
        case 10: return LL_ADC_CHANNEL_10;
        case 11: return LL_ADC_CHANNEL_11;
        case 12: return LL_ADC_CHANNEL_12;
        case 13: return LL_ADC_CHANNEL_13;
        case 14: return LL_ADC_CHANNEL_14;
        default: return LL_ADC_CHANNEL_15;
    }
}

uint16_t ADC_GetValue(ADC_CH_MASK Mask)
{
    const uint32_t channel = ADC_LL_Channel(ADC_GetChannelNumber(Mask));

    LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, channel);
    LL_ADC_SetChannelSamplingTime(ADC1, channel, LL_ADC_SAMPLINGTIME_41CYCLES_5);

    LL_ADC_ClearFlag_EOS(ADC1);
    LL_ADC_REG_StartConversionSWStart(ADC1);
    while (!LL_ADC_IsActiveFlag_EOS(ADC1))
        ;

    return (uint16_t)LL_ADC_REG_ReadConversionData12(ADC1);
}
