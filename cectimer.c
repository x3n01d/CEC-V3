#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ceccommon.h"
#include "cectimer.h"

#include "py32f071_ll_bus.h"
#include "py32f071_ll_tim.h"

/* CEC time base for the digital modes.
 *
 * The original CEC firmware used the DP32G030 TIMER_BASE0 "high count" channel
 * with a 1 us tick and a programmable reload value.  The PY32 has no such
 * block, so TIM1 is used instead: the prescaler divides the 48 MHz core clock
 * down to 1 MHz and the auto-reload register holds the same reload value the
 * CEC code used (1000 = 1 ms, 820 = one 1200 Bd APRS bit, 4 = FT8 sample).
 */

#define CEC_TIMER TIM1

uint32_t timeIncVal = 0;

static uint32_t s_reload = 1000;

void HandlerTIMER_BASE0(void)
{
    timeIncVal++;
}

void TIM1_BRK_UP_TRG_COM_IRQHandler(void)
{
    if (LL_TIM_IsActiveFlag_UPDATE(CEC_TIMER))
    {
        LL_TIM_ClearFlag_UPDATE(CEC_TIMER);
        HandlerTIMER_BASE0();
    }
}

void CECTimer0Enable(uint8_t timerType)
{
    uint32_t reload = 1000;

    if (timerType == CEC_TIMER_MSEC)
        reload = 1000;
    else if (timerType == CEC_TIMER_APRS)
        reload = 820;
    else if (timerType == CEC_TIMER_FT8)
        reload = 4;

    s_reload = reload;

    LL_APB1_GRP2_EnableClock(LL_APB1_GRP2_PERIPH_TIM1);

    LL_TIM_DisableCounter(CEC_TIMER);
    LL_TIM_SetCounterMode(CEC_TIMER, LL_TIM_COUNTERMODE_UP);
    /* 48 MHz / 48 = 1 MHz -> one timer tick is 1 us. */
    LL_TIM_SetPrescaler(CEC_TIMER, 48 - 1);
    LL_TIM_SetAutoReload(CEC_TIMER, s_reload - 1);
    LL_TIM_SetCounter(CEC_TIMER, 0);

    LL_TIM_ClearFlag_UPDATE(CEC_TIMER);
    LL_TIM_EnableIT_UPDATE(CEC_TIMER);

    NVIC_SetPriority(TIM1_BRK_UP_TRG_COM_IRQn, 1);
    NVIC_EnableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);

    LL_TIM_EnableCounter(CEC_TIMER);
}

void CECTimer0Disable(void)
{
    LL_TIM_DisableCounter(CEC_TIMER);
    LL_TIM_DisableIT_UPDATE(CEC_TIMER);
    LL_TIM_ClearFlag_UPDATE(CEC_TIMER);
    NVIC_DisableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
}
