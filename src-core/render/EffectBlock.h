#pragma once

/***************************************************************
 * Effect Blocks prototype — TimoVinkk/xLights fork (effect-blocks)
 **************************************************************/

#include <map>
#include <memory>
#include <vector>

class Effect;
class EffectLayer;
class RenderBuffer;

class EffectBlock
{
public:
    static constexpr int kMaxChildLayers = 8;

    EffectBlock();
    ~EffectBlock();

    EffectBlock(const EffectBlock&) = delete;
    EffectBlock& operator=(const EffectBlock&) = delete;

    // Keyed by host Effect* (layer-local GetID() is not unique across layers).
    std::vector<std::unique_ptr<EffectLayer>>& ChildLayers(Effect* hostEffect);
    const std::vector<std::unique_ptr<EffectLayer>>& ChildLayers(Effect* hostEffect) const;

    void Erase(Effect* hostEffect);

    // Composites child layers into host RenderBuffer for the current frame.
    void RenderIntoBuffer(Effect* hostEffect, RenderBuffer& output);

    static EffectBlock& Registry();

private:
    std::map<Effect*, std::vector<std::unique_ptr<EffectLayer>>> _childLayersByHost;
};
