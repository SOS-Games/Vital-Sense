#pragma once

#include "vs_runtime_state.h"

namespace vs_relation_circle
{

void HideRelationCircles();
void TickRelationCircles(RuntimeStateView& state, const char* pluginName);

} // namespace vs_relation_circle
