// SquachWatch-CYD — LR2021 2.4 GHz / FLRC modem setup. See the header.
#include "lora_lr2021_modem.h"

#if SQUACH_LORA && defined(LORA_LR2021) && (defined(LORA_LR2021_24GHZ) || defined(LORA_LR2021_FLRC))
#include <RadioLib.h>

namespace Lr2021Hf {

static_assert((uint8_t)FlrcCr::HALF == RADIOLIB_LR2021_FLRC_CR_1_2, "FLRC CR 1/2");
static_assert((uint8_t)FlrcCr::THREE_QUARTERS == RADIOLIB_LR2021_FLRC_CR_3_4, "FLRC CR 3/4");
static_assert((uint8_t)FlrcCr::UNCODED == RADIOLIB_LR2021_FLRC_CR_1_0, "FLRC CR 1/1");
static_assert((uint8_t)FlrcCr::TWO_THIRDS == RADIOLIB_LR2021_FLRC_CR_2_3, "FLRC CR 2/3");

static uint8_t shapeOf(Shape s) {
    switch (s) {
        case Shape::BT_0_3: return RADIOLIB_SHAPING_0_3;
        case Shape::BT_0_5: return RADIOLIB_SHAPING_0_5;
        case Shape::BT_0_7: return RADIOLIB_SHAPING_0_7;
        case Shape::BT_1_0: return RADIOLIB_SHAPING_1_0;
        default:            return RADIOLIB_SHAPING_NONE;
    }
}

int16_t applyFlrc(LR2021& radio, const Lora::Profile& p, float tcxoVolts, bool alreadyFlrc) {
    Plan plan;
    if (!planFor(p, plan)) return RADIOLIB_ERR_INVALID_BIT_RATE;
    if (plan.air != Air::FLRC && plan.air != Air::ELRS_FLRC) return RADIOLIB_ERR_WRONG_MODEM;

    int16_t st;
    if (!alreadyFlrc) {
        // beginFLRC resets the chip (it probes the version register) and
        // leaves the modem in FLRC at this frequency. The calls below replace
        // every default it picked, including the sync word it just wrote.
        st = radio.beginFLRC(plan.freqHz / 1000000.0f, plan.bitrateKbps,
                             (uint8_t)plan.flrcCr, 10, plan.preamble,
                             shapeOf(plan.shape), tcxoVolts);
        if (st != RADIOLIB_ERR_NONE) return st;
    } else {
        st = radio.standby();
        if (st != RADIOLIB_ERR_NONE) return st;
        st = radio.setFrequency(plan.freqHz / 1000000.0f);
        if (st != RADIOLIB_ERR_NONE) return st;
        st = radio.setBitRate((float)plan.bitrateKbps);
        if (st != RADIOLIB_ERR_NONE) return st;
        st = radio.setCodingRate((uint8_t)plan.flrcCr);
        if (st != RADIOLIB_ERR_NONE) return st;
        st = radio.setDataShaping(shapeOf(plan.shape));
        if (st != RADIOLIB_ERR_NONE) return st;
        st = radio.setPreambleLength(plan.preamble);
        if (st != RADIOLIB_ERR_NONE) return st;
    }

    uint8_t word[4] = {
        (uint8_t)(plan.flrcSync >> 24), (uint8_t)(plan.flrcSync >> 16),
        (uint8_t)(plan.flrcSync >> 8),  (uint8_t)plan.flrcSync,
    };
    st = radio.setSyncWord(word, 4);
    if (st != RADIOLIB_ERR_NONE) return st;
    st = radio.setCRC(plan.crcBytes);
    if (st != RADIOLIB_ERR_NONE) return st;
    if (plan.variable) st = radio.variablePacketLengthMode(RADIOLIB_LR2021_MAX_PACKET_LENGTH);
    else               st = radio.fixedPacketLengthMode(plan.implicitLen);
    if (st != RADIOLIB_ERR_NONE) return st;
    // Frequency selects the PA. Set the power after it, including on a warm
    // reconfigure, so a hop that crossed 1.5 GHz is not still on the other PA.
    st = radio.setOutputPower(10);
    return st;
}

}

#endif
