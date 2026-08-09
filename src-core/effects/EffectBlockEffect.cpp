/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include "EffectBlockEffect.h"

#include "../render/EffectBlock.h"
#include "../render/RenderBuffer.h"

#include "../../include/Off.xpm"

EffectBlockEffect::EffectBlockEffect(int i)
    : RenderableEffect(i, "Effect Block", Off, Off, Off, Off, Off)
{
}

EffectBlockEffect::~EffectBlockEffect() = default;

void EffectBlockEffect::Render(Effect* effect, const SettingsMap& settings, RenderBuffer& buffer)
{
    (void)settings;
    EffectBlock::Registry().RenderIntoBuffer(effect, buffer);
}
