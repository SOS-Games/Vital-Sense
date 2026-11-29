#pragma once

#include "vs_runtime_state.h"

#include <string>
#include <vector>

namespace vs_marker_render
{

// Same name list the KO icons try: bare filename (GUI group root is gui/gfx),
// gui/gfx and mods/<plugin>/gui/gfx paths, and both slash directions.
void CollectIconTextureCandidates(const char* pluginName, const char* texture, std::vector<std::string>* candidatesOut);

bool EnsureProjectionUtility(RuntimeStateView& state);
bool ProjectWorldToOverlayPixels(
    RuntimeStateView& state,
    const Ogre::Vector3& worldPos,
    float* pixelXOut,
    float* pixelYOut,
    int* viewWidthOut,
    int* viewHeightOut);
void HideAllKoMarkerWidgets(RuntimeStateView& state, const char* pluginName);
void TickKoMarkerRender(RuntimeStateView& state, const char* pluginName);

} // namespace vs_marker_render
