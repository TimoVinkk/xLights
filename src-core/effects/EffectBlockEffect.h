#pragma once

/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include "RenderableEffect.h"

class EffectBlockEffect : public RenderableEffect
{
public:
    explicit EffectBlockEffect(int id);
    ~EffectBlockEffect() override;

    bool CanBeRandom() override { return false; }
    void Render(Effect* effect, const SettingsMap& settings, RenderBuffer& buffer) override;
    bool CanRenderPartialTimeInterval() const override { return true; }

protected:
private:
};
