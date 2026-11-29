// Relation circles for conscious characters.
//
// Classification follows Character Highlight by BFrizzleFoShizzle (GPL-3.0):
// https://github.com/BFrizzleFoShizzle/KenshiLib_Examples
// Squad, enemy, ally, and the neutral relation gradient are that mod's rules.
// Faction diplomats, including diplomats added by other mods, and the
// once-per-second relation cache (no work while the highlight key is up)
// follow the Mod Config Menu fork by xxxLEOPARDxxx (GPL-3.0, NexusMods 2233).
// Vital Sense remains GPL-3.0. Original plugin author: Emkej8.

#include "vs_relation_circle.h"

#include "vs_character_lookup.h"
#include "vs_keybind.h"
#include "vs_log.h"
#include "vs_marker_render.h"

#include <kenshi/Faction.h>
#include <kenshi/FactionRelations.h>
#include <kenshi/GameWorld.h>
#include <kenshi/Globals.h>
#include <kenshi/PlayerInterface.h>
#include <mygui/MyGUI_Exception.h>
#include <mygui/MyGUI_Gui.h>
#include <mygui/MyGUI_ImageBox.h>
#include <mygui/MyGUI_LayerManager.h>
#include <mygui/MyGUI_RenderManager.h>
#include <ogre/OgreException.h>
#include <ogre/OgreResourceGroupManager.h>

#include <Windows.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace vs_relation_circle
{
namespace
{
const size_t kMaxRelationCircles = 256;
const DWORD kRelationRecheckMs = 1000;
const DWORD kRelationCacheKeepMs = 8000;
const float kCentimetersToWorldUnits = 0.01f;
const DWORD kRelationDiagLogIntervalMs = 2000;
const char* kFilledTextureFile = "relation_circle_filled_64px.png";
const char* kRingTextureFile = "relation_circle_ring_64px.png";

enum RelationCircleCategory
{
    CIRCLE_SQUAD = 0,
    CIRCLE_ENEMY = 1,
    CIRCLE_ALLY = 2,
    CIRCLE_NEUTRAL = 3,
    CIRCLE_DIPLOMAT = 4
};

struct RelationClassEntry
{
    int category;
    float relation;
    MyGUI::Colour colour;
    DWORD classifiedMs;
    unsigned int configRevision;
};

struct CircleWidget
{
    MyGUI::ImageBox* icon;
    bool textureReady;
    bool textureFilled;
    bool colourValid;
    float red;
    float green;
    float blue;
    float alpha;
    bool positionValid;
    int positionLeft;
    int positionTop;
    int positionSize;
    bool visible;
};

struct CircleDrawItem
{
    Ogre::Vector3 worldPos;
    MyGUI::Colour colour;
    float distanceSq;
};

std::map<ProbeHandleKey, RelationClassEntry> gRelationCache;
std::vector<CircleWidget> gWidgets;
std::vector<CircleDrawItem> gDrawItems;
unsigned int gWidgetSerial = 0;
bool gOverlayLive = false;
DWORD gTextureAttemptNotBeforeMs = 0;
DWORD gTextureFailureLogMs = 0;
int gTextureReadyLoggedStyle = -1;
std::string gResolvedFilledName;
std::string gResolvedRingName;
const char* gCircleLayerName = "Back";
bool gCircleLayerUnderUi = true;
bool gCircleLayerLogged = false;
const DWORD kTextureRetryMs = 500;
const DWORD kTextureFailureLogIntervalMs = 2000;
bool gDiagEnabled = false;
DWORD gDiagLastLogMs = 0;
unsigned int gDiagSeen = 0;
unsigned int gDiagDrawn = 0;
unsigned int gDiagCacheHits = 0;
unsigned int gDiagCacheMisses = 0;
unsigned int gDiagSkippedDowned = 0;

ProbeHandleKey MakeHandleKey(const hand& source)
{
    ProbeHandleKey key;
    key.type = static_cast<unsigned int>(source.type);
    key.index = static_cast<unsigned int>(source.index);
    key.serial = static_cast<unsigned int>(source.serial);
    return key;
}

float ClampFloat(float value, float minValue, float maxValue)
{
    if (value < minValue)
    {
        return minValue;
    }
    if (value > maxValue)
    {
        return maxValue;
    }
    return value;
}

int ClampInt(int value, int minValue, int maxValue)
{
    if (value < minValue)
    {
        return minValue;
    }
    if (value > maxValue)
    {
        return maxValue;
    }
    return value;
}

bool AnyCategoryEnabled(const PluginConfig& config)
{
    return config.showRelationCircleSquad
        || config.showRelationCircleEnemy
        || config.showRelationCircleAlly
        || config.showRelationCircleNeutral
        || config.showRelationCircleDiplomat;
}

bool CategoryEnabled(const PluginConfig& config, int category)
{
    if (category == CIRCLE_SQUAD)
    {
        return config.showRelationCircleSquad;
    }
    if (category == CIRCLE_ENEMY)
    {
        return config.showRelationCircleEnemy;
    }
    if (category == CIRCLE_ALLY)
    {
        return config.showRelationCircleAlly;
    }
    if (category == CIRCLE_DIPLOMAT)
    {
        return config.showRelationCircleDiplomat;
    }
    if (category == CIRCLE_NEUTRAL)
    {
        return config.showRelationCircleNeutral;
    }
    return false;
}

MyGUI::Colour LerpColour(const MyGUI::Colour& from, const MyGUI::Colour& to, float t)
{
    const float clamped = ClampFloat(t, 0.0f, 1.0f);
    return MyGUI::Colour(
        from.red + ((to.red - from.red) * clamped),
        from.green + ((to.green - from.green) * clamped),
        from.blue + ((to.blue - from.blue) * clamped),
        from.alpha + ((to.alpha - from.alpha) * clamped));
}

MyGUI::Colour NeutralColour(const PluginConfig& config, float relation)
{
    if (!config.relationCircleNeutralUseGradient)
    {
        return config.relationCircleNeutralFlatColour;
    }

    const float clampedRelation = ClampFloat(relation, -100.0f, 100.0f);
    const float t = clampedRelation / 100.0f;
    if (t < 0.0f)
    {
        return LerpColour(config.relationCircleNeutralLowColour, config.relationCircleNeutralZeroColour, t + 1.0f);
    }
    return LerpColour(config.relationCircleNeutralZeroColour, config.relationCircleNeutralHighColour, t);
}

MyGUI::Colour ColourForCategory(const PluginConfig& config, int category, float relation)
{
    MyGUI::Colour colour = config.relationCircleNeutralFlatColour;
    if (category == CIRCLE_SQUAD)
    {
        colour = config.relationCircleSquadColour;
    }
    else if (category == CIRCLE_ENEMY)
    {
        colour = config.relationCircleEnemyColour;
    }
    else if (category == CIRCLE_ALLY)
    {
        colour = config.relationCircleAllyColour;
    }
    else if (category == CIRCLE_DIPLOMAT)
    {
        colour = config.relationCircleDiplomatColour;
    }
    else
    {
        colour = NeutralColour(config, relation);
    }

    colour.alpha *= ClampFloat(config.relationCircleOpacity, 0.0f, 1.0f);
    return colour;
}

bool IsWithinHighlightRange(const PluginConfig& config, const Ogre::Vector3& sourcePos, const Ogre::Vector3& targetPos, float* distanceSqOut)
{
    const float dx = targetPos.x - sourcePos.x;
    const float dz = targetPos.z - sourcePos.z;
    const float distanceSq = (dx * dx) + (dz * dz);
    if (distanceSqOut)
    {
        *distanceSqOut = distanceSq;
    }
    if (config.maxHighlightDistanceMeters == 0)
    {
        return true;
    }

    const float maxDistance = static_cast<float>(config.maxHighlightDistanceMeters);
    return distanceSq <= (maxDistance * maxDistance);
}

bool IsCharacterValidSafe(Character* candidate)
{
    if (!candidate)
    {
        return false;
    }

    bool valid = false;
    __try
    {
        valid = candidate->isValid();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return valid;
}

bool TryReadSnapshotSafe(Character* candidate, bool* onScreenOut, Ogre::Vector3* posOut, hand* handleOut)
{
    if (!candidate || !onScreenOut || !posOut || !handleOut)
    {
        return false;
    }

    __try
    {
        *onScreenOut = candidate->isOnScreen;
        *posOut = candidate->getPosition();
        *handleOut = candidate->getHandle();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return true;
}

bool TryReadCameraCenterSafe(Ogre::Vector3* cameraCenterOut)
{
    if (!cameraCenterOut || !ou)
    {
        return false;
    }

    __try
    {
        *cameraCenterOut = ou->getCameraCenter();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return true;
}

bool IsConsciousForCircleSafe(Character* candidate)
{
    if (!candidate)
    {
        return false;
    }

    bool conscious = false;
    __try
    {
        const bool dead = candidate->isDead() || candidate->medical.isDead() || candidate->medical.dead;
        const ProneState proneState = candidate->_currentProneState;
        const bool unconscious = candidate->isUnconcious()
            || proneState == PS_KO
            || proneState == PS_PLAYING_DEAD;
        conscious = !dead && !unconscious;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return conscious;
}

bool IsOwnCharacterSafe(Character* candidate)
{
    if (!candidate)
    {
        return false;
    }

    bool ownCharacter = false;
    __try
    {
        ownCharacter = candidate->isPlayerCharacter();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        ownCharacter = false;
    }

    if (ownCharacter)
    {
        return true;
    }

    return vs_character_lookup::IsCharacterInPlayerSquadSafe(candidate);
}

// Raw diplomatic-status flag (FCS NPC type Diplomat). factorInBiome is false so
// the highlight follows the character data, including diplomats added by mods,
// and does not also require them to be standing in their home biome.
bool IsFactionDiplomatSafe(Character* candidate)
{
    if (!candidate)
    {
        return false;
    }

    bool diplomat = false;
    __try
    {
        diplomat = candidate->isDiplomaticStatus(false);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        diplomat = false;
    }
    return diplomat;
}

bool IsHighlightEnemySafe(Character* candidate, const lektor<Character*>& playerCharacters)
{
    if (!candidate || !playerCharacters.valid())
    {
        return false;
    }

    for (lektor<Character*>::const_iterator it = playerCharacters.begin(); it != playerCharacters.end(); ++it)
    {
        Character* playerCharacter = *it;
        if (!playerCharacter || playerCharacter == candidate)
        {
            continue;
        }

        bool isEnemy = false;
        __try
        {
            isEnemy = candidate->isEnemy(playerCharacter, true);
            if (!isEnemy)
            {
                isEnemy = playerCharacter->areYouGonnaGetMe(candidate);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            isEnemy = false;
        }

        if (isEnemy)
        {
            return true;
        }
    }

    return false;
}

bool IsHighlightAllySafe(Character* candidate, const lektor<Character*>& playerCharacters)
{
    if (!candidate || !playerCharacters.valid())
    {
        return false;
    }

    bool hasComparablePlayerCharacter = false;
    for (lektor<Character*>::const_iterator it = playerCharacters.begin(); it != playerCharacters.end(); ++it)
    {
        Character* playerCharacter = *it;
        if (!playerCharacter || playerCharacter == candidate)
        {
            continue;
        }

        hasComparablePlayerCharacter = true;
        bool isAlly = false;
        __try
        {
            isAlly = candidate->isAlly(playerCharacter, true);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }

        if (!isAlly)
        {
            return false;
        }
    }

    return hasComparablePlayerCharacter;
}

bool TryReadFactionRelationSafe(Character* candidate, float* relationOut)
{
    if (relationOut)
    {
        *relationOut = 0.0f;
    }
    if (!candidate || !relationOut || !ou || !ou->player)
    {
        return false;
    }

    __try
    {
        Faction* playerFaction = ou->player->getFaction();
        if (!playerFaction)
        {
            playerFaction = ou->player->participant;
        }

        if (!playerFaction || !candidate->hasFaction())
        {
            return false;
        }

        Faction* faction = candidate->getFaction();
        if (!faction || !faction->relations)
        {
            return false;
        }

        *relationOut = faction->relations->getFactionRelation(playerFaction);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        *relationOut = 0.0f;
        return false;
    }

    return true;
}

// Squad first, then diplomat (purple regardless of faction relation), then
// hostile/aggressive, then ally, then the neutral gradient. An empty squad
// does not count as allied with everyone.
void ClassifyCharacter(Character* candidate, int* categoryOut, float* relationOut)
{
    if (categoryOut)
    {
        *categoryOut = CIRCLE_NEUTRAL;
    }
    if (relationOut)
    {
        *relationOut = 0.0f;
    }
    if (!candidate || !categoryOut || !relationOut)
    {
        return;
    }

    if (IsOwnCharacterSafe(candidate))
    {
        *categoryOut = CIRCLE_SQUAD;
        return;
    }

    if (IsFactionDiplomatSafe(candidate))
    {
        *categoryOut = CIRCLE_DIPLOMAT;
        return;
    }

    if (ou && ou->player && ou->player->playerCharacters.valid())
    {
        const lektor<Character*>& playerCharacters = ou->player->playerCharacters;
        if (IsHighlightEnemySafe(candidate, playerCharacters))
        {
            *categoryOut = CIRCLE_ENEMY;
            return;
        }
        if (IsHighlightAllySafe(candidate, playerCharacters))
        {
            *categoryOut = CIRCLE_ALLY;
            return;
        }
    }

    float relation = 0.0f;
    TryReadFactionRelationSafe(candidate, &relation);
    *categoryOut = CIRCLE_NEUTRAL;
    *relationOut = relation;
}

bool TryGetFreshClass(const ProbeHandleKey& key, DWORD nowMs, unsigned int configRevision, RelationClassEntry* outEntry)
{
    if (!outEntry)
    {
        return false;
    }

    std::map<ProbeHandleKey, RelationClassEntry>::iterator it = gRelationCache.find(key);
    if (it == gRelationCache.end())
    {
        return false;
    }
    if (it->second.configRevision != configRevision)
    {
        return false;
    }
    if ((nowMs - it->second.classifiedMs) >= kRelationRecheckMs)
    {
        return false;
    }

    *outEntry = it->second;
    return true;
}

void StoreClass(const ProbeHandleKey& key, const RelationClassEntry& entry)
{
    gRelationCache[key] = entry;
}

void PruneRelationCache(DWORD nowMs)
{
    std::map<ProbeHandleKey, RelationClassEntry>::iterator it = gRelationCache.begin();
    while (it != gRelationCache.end())
    {
        const DWORD ageMs = nowMs - it->second.classifiedMs;
        if (ageMs > kRelationCacheKeepMs)
        {
            gRelationCache.erase(it++);
        }
        else
        {
            ++it;
        }
    }
}

void SetWidgetVisible(MyGUI::Widget* widget, bool visible)
{
    if (!widget)
    {
        return;
    }

    __try
    {
        widget->setVisible(visible);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

void HideAllWidgets()
{
    for (size_t i = 0; i < gWidgets.size(); ++i)
    {
        SetWidgetVisible(gWidgets[i].icon, false);
        gWidgets[i].visible = false;
    }
}

std::string DescribeTextureGroups(const std::string& name)
{
    std::string found;
    try
    {
        Ogre::ResourceGroupManager& manager = Ogre::ResourceGroupManager::getSingleton();
        const char* groups[2];
        groups[0] = "GUI";
        groups[1] = "General";
        for (int i = 0; i < 2; ++i)
        {
            bool exists = false;
            try
            {
                exists = manager.resourceExists(groups[i], name);
            }
            catch (...)
            {
                exists = false;
            }

            if (!exists)
            {
                continue;
            }

            if (!found.empty())
            {
                found += ",";
            }
            found += groups[i];
        }
    }
    catch (const std::exception& ex)
    {
        const char* what = ex.what();
        return std::string("lookup failed: ") + (what ? what : "std::exception");
    }
    catch (...)
    {
        return "lookup failed";
    }

    if (found.empty())
    {
        return "none";
    }
    return found;
}

void AppendTextureFailure(std::string* failures, const std::string& name, const std::string& error)
{
    if (failures == 0)
    {
        return;
    }

    if (!failures->empty())
    {
        *failures += "; ";
    }

    *failures += "name='";
    *failures += name;
    *failures += "' group=";
    *failures += DescribeTextureGroups(name);
    *failures += " error=";
    *failures += error;
}

void LogTextureFailures(const char* pluginName, const std::string& failures)
{
    const DWORD nowMs = GetTickCount();
    if (gTextureFailureLogMs != 0 && (nowMs - gTextureFailureLogMs) < kTextureFailureLogIntervalMs)
    {
        return;
    }

    gTextureFailureLogMs = nowMs;
    const std::string plugin = (pluginName && pluginName[0] != '\0') ? pluginName : "Vital-Sense";
    vs_log::LogWarn(plugin.c_str(), std::string("relation circle texture failed; retrying. ") + failures);
}

void LogTextureReady(const char* pluginName, bool filled, const std::string& name)
{
    const int style = filled ? 1 : 0;
    if (gTextureReadyLoggedStyle == style)
    {
        return;
    }

    gTextureReadyLoggedStyle = style;
    const std::string plugin = (pluginName && pluginName[0] != '\0') ? pluginName : "Vital-Sense";
    std::stringstream line;
    line << "relation circle texture ready name='" << name
         << "' group=" << DescribeTextureGroups(name)
         << " style=" << (filled ? "filled" : "ring");
    vs_log::LogInfo(plugin.c_str(), line.str());
}

bool ApplyCircleTexture(CircleWidget& widget, const char* pluginName, bool filled)
{
    if (!widget.icon)
    {
        return false;
    }

    const char* fileName = filled ? kFilledTextureFile : kRingTextureFile;
    const std::string plugin = (pluginName && pluginName[0] != '\0') ? pluginName : "Vital-Sense";
    std::string& resolvedName = filled ? gResolvedFilledName : gResolvedRingName;
    const bool usedCachedName = !resolvedName.empty();
    std::vector<std::string> candidates;
    if (usedCachedName)
    {
        candidates.push_back(resolvedName);
    }
    else
    {
        vs_marker_render::CollectIconTextureCandidates(plugin.c_str(), fileName, &candidates);
    }

    std::string failures;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        const std::string& candidate = candidates[i];
        std::string error;
        bool applied = false;
        try
        {
            widget.icon->setImageTexture(candidate);
            applied = true;
        }
        catch (const Ogre::Exception& ex)
        {
            error = ex.getFullDescription().c_str();
        }
        catch (const MyGUI::Exception& ex)
        {
            error = ex.getFullDescription();
        }
        catch (const std::exception& ex)
        {
            const char* what = ex.what();
            error = what ? what : "std::exception";
        }
        catch (...)
        {
            error = "unknown exception";
        }

        if (!applied)
        {
            AppendTextureFailure(&failures, candidate, error.empty() ? "setImageTexture failed" : error);
            continue;
        }

        try
        {
            const MyGUI::IntSize imageSize = widget.icon->getImageSize();
            if (imageSize.width > 0 && imageSize.height > 0 && imageSize.width <= 512 && imageSize.height <= 512)
            {
                widget.icon->setImageCoord(MyGUI::IntCoord(0, 0, imageSize.width, imageSize.height));
                widget.icon->setImageTile(MyGUI::IntSize(imageSize.width, imageSize.height));
                widget.textureReady = true;
                widget.textureFilled = filled;
                resolvedName = candidate;
                LogTextureReady(pluginName, filled, candidate);
                return true;
            }

            std::stringstream sizeError;
            sizeError << "image size " << imageSize.width << "x" << imageSize.height;
            error = sizeError.str();
        }
        catch (const Ogre::Exception& ex)
        {
            error = ex.getFullDescription().c_str();
        }
        catch (const MyGUI::Exception& ex)
        {
            error = ex.getFullDescription();
        }
        catch (const std::exception& ex)
        {
            const char* what = ex.what();
            error = what ? what : "std::exception";
        }
        catch (...)
        {
            error = "image size probe failed";
        }

        AppendTextureFailure(&failures, candidate, error.empty() ? "image size probe failed" : error);
    }

    widget.textureReady = false;
    if (usedCachedName)
    {
        resolvedName.clear();
        return ApplyCircleTexture(widget, pluginName, filled);
    }
    if (failures.empty())
    {
        failures = "no texture names to try";
    }
    LogTextureFailures(plugin.c_str(), failures);
    return false;
}

bool LayerExists(const char* layerName)
{
    if (!layerName)
    {
        return false;
    }

    MyGUI::LayerManager* layers = MyGUI::LayerManager::getInstancePtr();
    if (!layers)
    {
        return false;
    }

    bool exists = false;
    try
    {
        exists = layers->isExist(layerName);
    }
    catch (...)
    {
        exists = false;
    }
    return exists;
}

bool LayerIsUnderGameWindows(const char* layerName)
{
    return layerName != 0
        && (std::strcmp(layerName, "Back") == 0
            || std::strcmp(layerName, "Wallpaper") == 0
            || std::strcmp(layerName, "Overlapped") == 0);
}

void LogCircleLayerOnce(const char* pluginName)
{
    if (gCircleLayerLogged)
    {
        return;
    }
    gCircleLayerLogged = true;
    const std::string plugin = (pluginName && pluginName[0] != '\0') ? pluginName : "Vital-Sense";
    std::stringstream line;
    line << "relation circle layer=" << gCircleLayerName
         << (gCircleLayerUnderUi ? " (under game windows)" : " (overlap-culled; this layer is not below the windows)")
         << "; KO markers stay on Top";
    vs_log::LogInfo(plugin.c_str(), line.str());
}

bool IsVitalSenseWidget(MyGUI::Widget* widget)
{
    if (!widget)
    {
        return false;
    }
    const std::string& name = widget->getName();
    return name.size() >= 3 && name.compare(0, 3, "VS_") == 0;
}

bool IsNearlyFullscreen(MyGUI::Widget* widget)
{
    MyGUI::RenderManager* render = MyGUI::RenderManager::getInstancePtr();
    if (!render || !widget)
    {
        return false;
    }

    const MyGUI::IntSize& view = render->getViewSize();
    if (view.width <= 0 || view.height <= 0)
    {
        return false;
    }

    const MyGUI::IntCoord absCoord = widget->getAbsoluteCoord();
    return absCoord.width * 100 >= view.width * 92
        && absCoord.height * 100 >= view.height * 92;
}

bool CircleCoveredByGameUi(int left, int top, int sizePx)
{
    MyGUI::LayerManager* layers = MyGUI::LayerManager::getInstancePtr();
    if (!layers)
    {
        return false;
    }

    MyGUI::Widget* hit = 0;
    try
    {
        hit = layers->getWidgetFromPoint(left + (sizePx / 2), top + (sizePx / 2));
    }
    catch (...)
    {
        return false;
    }

    if (!hit)
    {
        return false;
    }

    for (MyGUI::Widget* cursor = hit; cursor != 0; cursor = cursor->getParent())
    {
        if (IsVitalSenseWidget(cursor))
        {
            return false;
        }
    }

    if (IsNearlyFullscreen(hit))
    {
        return false;
    }

    return true;
}

bool CreateCircleWidget(const char* pluginName)
{
    (void)pluginName;
    MyGUI::Gui* gui = MyGUI::Gui::getInstancePtr();
    if (!gui)
    {
        return false;
    }

    const char* layerCandidates[] = { "Back", "Wallpaper", "Overlapped", "Main", "Top" };
    const char* chosenLayer = 0;
    MyGUI::ImageBox* icon = 0;
    std::stringstream name;
    name << "VS_RelationCircle_" << gWidgets.size() << "_" << gWidgetSerial++;
    for (int layerIndex = 0; layerIndex < 5 && icon == 0; ++layerIndex)
    {
        if (!LayerExists(layerCandidates[layerIndex]))
        {
            continue;
        }

        try
        {
            icon = gui->createWidget<MyGUI::ImageBox>(
                "ImageBox",
                MyGUI::IntCoord(0, 0, 13, 13),
                MyGUI::Align::Default,
                layerCandidates[layerIndex],
                name.str());
            if (icon)
            {
                chosenLayer = layerCandidates[layerIndex];
            }
        }
        catch (...)
        {
            icon = 0;
        }
    }

    if (!icon || !chosenLayer)
    {
        return false;
    }

    gCircleLayerName = chosenLayer;
    gCircleLayerUnderUi = LayerIsUnderGameWindows(gCircleLayerName);
    LogCircleLayerOnce(pluginName);

    try
    {

        icon->setNeedMouseFocus(false);
        icon->setVisible(false);

        CircleWidget widget = {};
        widget.icon = icon;
        widget.textureReady = false;
        widget.textureFilled = true;
        widget.colourValid = false;
        widget.positionValid = false;
        widget.visible = false;
        gWidgets.push_back(widget);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

void EnsureWidgetPool(size_t requiredCount, const char* pluginName)
{
    if (requiredCount > kMaxRelationCircles)
    {
        requiredCount = kMaxRelationCircles;
    }

    while (gWidgets.size() < requiredCount)
    {
        if (!CreateCircleWidget(pluginName))
        {
            return;
        }
    }
}

bool CloserCircleDrawItem(const CircleDrawItem& a, const CircleDrawItem& b)
{
    return a.distanceSq < b.distanceSq;
}

void EmitDiagLogIfDue(const char* pluginName, DWORD nowMs)
{
    if (!gDiagEnabled || !pluginName)
    {
        gDiagLastLogMs = 0;
        gDiagSeen = 0;
        gDiagDrawn = 0;
        gDiagCacheHits = 0;
        gDiagCacheMisses = 0;
        gDiagSkippedDowned = 0;
        return;
    }

    if (gDiagLastLogMs != 0 && (nowMs - gDiagLastLogMs) < kRelationDiagLogIntervalMs)
    {
        return;
    }
    gDiagLastLogMs = nowMs;

    if (gDiagSeen == 0 && gDiagDrawn == 0 && gDiagCacheHits == 0 && gDiagCacheMisses == 0)
    {
        return;
    }

    std::stringstream line;
    line << "relation circle diag seen=" << gDiagSeen
         << " drawn=" << gDiagDrawn
         << " cache_hits=" << gDiagCacheHits
         << " cache_misses=" << gDiagCacheMisses
         << " skipped_downed=" << gDiagSkippedDowned
         << " cache_entries=" << gRelationCache.size();
    vs_log::LogInfo(pluginName, line.str());
    gDiagSeen = 0;
    gDiagDrawn = 0;
    gDiagCacheHits = 0;
    gDiagCacheMisses = 0;
    gDiagSkippedDowned = 0;
}

void ApplyWidgetColour(CircleWidget& widget, const MyGUI::Colour& colour)
{
    if (!widget.icon)
    {
        return;
    }
    if (widget.colourValid
        && widget.red == colour.red
        && widget.green == colour.green
        && widget.blue == colour.blue
        && widget.alpha == colour.alpha)
    {
        return;
    }

    try
    {
        widget.icon->setColour(colour);
        widget.colourValid = true;
        widget.red = colour.red;
        widget.green = colour.green;
        widget.blue = colour.blue;
        widget.alpha = colour.alpha;
    }
    catch (...)
    {
    }
}

void ApplyWidgetPosition(CircleWidget& widget, int left, int top, int sizePx)
{
    if (!widget.icon)
    {
        return;
    }
    if (widget.positionValid
        && widget.positionLeft == left
        && widget.positionTop == top
        && widget.positionSize == sizePx)
    {
        return;
    }

    try
    {
        widget.icon->setCoord(left, top, sizePx, sizePx);
        widget.positionValid = true;
        widget.positionLeft = left;
        widget.positionTop = top;
        widget.positionSize = sizePx;
    }
    catch (...)
    {
    }
}

void ShowWidget(CircleWidget& widget)
{
    if (widget.visible)
    {
        return;
    }
    SetWidgetVisible(widget.icon, true);
    widget.visible = true;
}

void HideWidget(CircleWidget& widget)
{
    if (!widget.visible)
    {
        return;
    }
    SetWidgetVisible(widget.icon, false);
    widget.visible = false;
}

void DrawCircles(RuntimeStateView& state, const char* pluginName)
{
    const int sizePx = static_cast<int>(state.config.relationCircleSizePx);
    const size_t drawableCount = gDrawItems.size() < gWidgets.size() ? gDrawItems.size() : gWidgets.size();
    const DWORD nowMs = GetTickCount();
    const bool textureAttemptAllowed = gTextureAttemptNotBeforeMs == 0
        || (nowMs - gTextureAttemptNotBeforeMs) >= kTextureRetryMs;
    bool anyTextureFailed = false;
    bool textureSearchFailedThisFrame = false;
    for (size_t i = 0; i < drawableCount; ++i)
    {
        float pixelX = 0.0f;
        float pixelY = 0.0f;
        int projectedViewWidth = 0;
        int projectedViewHeight = 0;
        if (!vs_marker_render::ProjectWorldToOverlayPixels(
                state,
                gDrawItems[i].worldPos,
                &pixelX,
                &pixelY,
                &projectedViewWidth,
                &projectedViewHeight))
        {
            HideWidget(gWidgets[i]);
            continue;
        }

        int left = static_cast<int>(pixelX) - (sizePx / 2);
        int top = static_cast<int>(pixelY) - (sizePx / 2);
        if (projectedViewWidth > 0 && projectedViewHeight > 0)
        {
            const int maxLeft = (projectedViewWidth > sizePx) ? (projectedViewWidth - sizePx) : 0;
            const int maxTop = (projectedViewHeight > sizePx) ? (projectedViewHeight - sizePx) : 0;
            left = ClampInt(left, 0, maxLeft);
            top = ClampInt(top, 0, maxTop);
        }

        CircleWidget& widget = gWidgets[i];
        if (!widget.textureReady || widget.textureFilled != state.config.relationCircleFilled)
        {
            if (!textureAttemptAllowed || textureSearchFailedThisFrame)
            {
                HideWidget(widget);
                continue;
            }

            if (!ApplyCircleTexture(widget, pluginName, state.config.relationCircleFilled))
            {
                anyTextureFailed = true;
                textureSearchFailedThisFrame = true;
                HideWidget(widget);
                continue;
            }
        }
        if (CircleCoveredByGameUi(left, top, sizePx))
        {
            HideWidget(widget);
            continue;
        }
        ApplyWidgetColour(widget, gDrawItems[i].colour);
        ApplyWidgetPosition(widget, left, top, sizePx);
        ShowWidget(widget);
    }

    if (anyTextureFailed)
    {
        gTextureAttemptNotBeforeMs = nowMs;
    }
    else if (textureAttemptAllowed)
    {
        gTextureAttemptNotBeforeMs = 0;
    }

    for (size_t i = drawableCount; i < gWidgets.size(); ++i)
    {
        HideWidget(gWidgets[i]);
    }

    if (gDiagEnabled)
    {
        gDiagDrawn += static_cast<unsigned int>(drawableCount);
    }
}

void TickRelationCirclesInner(RuntimeStateView& state, const char* pluginName)
{
    gDiagEnabled = state.config.debugLogDiagnostics;
    const DWORD nowMs = GetTickCount();
    const bool gateOpen = state.config.enabled
        && state.config.showRelationCircles
        && AnyCategoryEnabled(state.config)
        && vs_keybind::IsHighlightGateOpen(state.config)
        && ou;

    if (!gateOpen)
    {
        if (gOverlayLive)
        {
            HideAllWidgets();
            gOverlayLive = false;
        }
        EmitDiagLogIfDue(pluginName, nowMs);
        return;
    }

    Ogre::Vector3 cameraCenter(0.0f, 0.0f, 0.0f);
    if (!TryReadCameraCenterSafe(&cameraCenter))
    {
        if (gOverlayLive)
        {
            HideAllWidgets();
            gOverlayLive = false;
        }
        return;
    }

    gOverlayLive = true;
    gDrawItems.clear();
    const float anchorYOffset = static_cast<float>(state.config.relationCircleYOffsetCm) * kCentimetersToWorldUnits;
    const ogre_unordered_set<Character*>::type& activeCharacters = ou->getCharacterUpdateList();
    for (auto it = activeCharacters.begin(); it != activeCharacters.end(); ++it)
    {
        Character* candidate = *it;
        if (!IsCharacterValidSafe(candidate))
        {
            continue;
        }

        bool onScreen = false;
        Ogre::Vector3 candidatePos(0.0f, 0.0f, 0.0f);
        hand targetHandle;
        if (!TryReadSnapshotSafe(candidate, &onScreen, &candidatePos, &targetHandle))
        {
            continue;
        }
        if (!onScreen || targetHandle.isNull())
        {
            continue;
        }

        float distanceSq = 0.0f;
        if (!IsWithinHighlightRange(state.config, cameraCenter, candidatePos, &distanceSq))
        {
            continue;
        }

        if (gDiagEnabled)
        {
            ++gDiagSeen;
        }

        if (!IsConsciousForCircleSafe(candidate))
        {
            if (gDiagEnabled)
            {
                ++gDiagSkippedDowned;
            }
            continue;
        }

        const ProbeHandleKey key = MakeHandleKey(targetHandle);
        RelationClassEntry classified;
        classified.category = CIRCLE_NEUTRAL;
        classified.relation = 0.0f;
        classified.colour = state.config.relationCircleNeutralFlatColour;
        classified.classifiedMs = nowMs;
        classified.configRevision = state.configRevision;
        if (TryGetFreshClass(key, nowMs, state.configRevision, &classified))
        {
            if (gDiagEnabled)
            {
                ++gDiagCacheHits;
            }
        }
        else
        {
            int category = CIRCLE_NEUTRAL;
            float relation = 0.0f;
            ClassifyCharacter(candidate, &category, &relation);
            classified.category = category;
            classified.relation = relation;
            classified.colour = ColourForCategory(state.config, category, relation);
            classified.classifiedMs = nowMs;
            classified.configRevision = state.configRevision;
            StoreClass(key, classified);
            if (gDiagEnabled)
            {
                ++gDiagCacheMisses;
            }
        }

        if (!CategoryEnabled(state.config, classified.category))
        {
            continue;
        }

        CircleDrawItem item;
        item.worldPos = candidatePos;
        item.worldPos.y += anchorYOffset;
        item.colour = classified.colour;
        item.distanceSq = distanceSq;
        gDrawItems.push_back(item);
    }

    if (gDrawItems.size() > kMaxRelationCircles)
    {
        std::nth_element(
            gDrawItems.begin(),
            gDrawItems.begin() + static_cast<std::vector<CircleDrawItem>::difference_type>(kMaxRelationCircles),
            gDrawItems.end(),
            CloserCircleDrawItem);
        gDrawItems.resize(kMaxRelationCircles);
    }

    EnsureWidgetPool(gDrawItems.size(), pluginName);
    DrawCircles(state, pluginName);
    PruneRelationCache(nowMs);
    EmitDiagLogIfDue(pluginName, nowMs);
}
} // namespace

void HideRelationCircles()
{
    HideAllWidgets();
    gOverlayLive = false;
}

void TickRelationCircles(RuntimeStateView& state, const char* pluginName)
{
    try
    {
        TickRelationCirclesInner(state, pluginName);
    }
    catch (...)
    {
        HideRelationCircles();
    }
}

} // namespace vs_relation_circle
