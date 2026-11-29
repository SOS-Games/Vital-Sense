#pragma once

#include "vs_runtime_state.h"

namespace vs_marker_render
{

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
