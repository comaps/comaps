#pragma once

#include <string>

#include "base/string_utils.hpp"

namespace dp
{
typedef uint8_t ExplorationTypeInt;
enum ExplorationType : ExplorationTypeInt
{
  // Ignore for accessibility.
  NOT_EXPLORABLE = 0,
  // Always read the label when the user goes nearby
  ANNOUNCE_LABEL_ALWAYS = 1,
  /**
   * Homing: play tone or vibration signal to help the user
   * find the location of overlays on screen.
   * There are multiple levels of homing, the numerical order matters.
   * I have reserved 3 bits for homing but you can add more.
   *
   * The highest level that is visible onscreen, excluding ALWAYS,
   * is selected as the global mode. Anything that has lower
   * level than the global mode will not be homed,
   * except ALWAYS which is always homed.
   */
  SIGNAL_HOMING_EXPLORATION = 2,
  SIGNAL_HOMING_SEARCH = 4,
  SIGNAL_HOMING_SELECTION = 6,
  SIGNAL_HOMING_ROUTING = 8,
  /* unused homing modes: 10, 12 */
  SIGNAL_HOMING_ALWAYS = 14,
  // next general-purpose flag = 16
  // max flag: 128 (but you can expand the size at the top)
};

constexpr ExplorationType operator|(ExplorationType a, ExplorationType b)
{
  return static_cast<ExplorationType>(static_cast<ExplorationTypeInt>(a) | static_cast<ExplorationTypeInt>(b));
}

constexpr ExplorationType operator&(ExplorationType a, ExplorationType b)
{
  return static_cast<ExplorationType>(static_cast<ExplorationTypeInt>(a) & static_cast<ExplorationTypeInt>(b));
}

constexpr bool operator>(ExplorationType a, ExplorationType b)
{
  return static_cast<ExplorationTypeInt>(a) > static_cast<ExplorationTypeInt>(b);
}

constexpr std::string DebugPrint(ExplorationType explorationType)
{
  return std::to_string(static_cast<ExplorationTypeInt>(explorationType));
}

constexpr ExplorationType ExplorationType_MASK_FOCUSABLE =
    ANNOUNCE_LABEL_ALWAYS | SIGNAL_HOMING_EXPLORATION;

constexpr ExplorationType ExplorationType_MASK_HOMING =
    SIGNAL_HOMING_EXPLORATION |
    SIGNAL_HOMING_SEARCH |
    SIGNAL_HOMING_SELECTION |
    SIGNAL_HOMING_ROUTING;

typedef ExplorationType HomingType;

/**
 * Do not subclass
 * See docs/SCREEN_READERS.md for more info
 */
struct AccessibilityNodeInfo
{
  AccessibilityNodeInfo(std::string accessibilityLabel, ExplorationType explorationType)
    : m_accessibilityLabel(std::move(accessibilityLabel))
    , m_explorationType(explorationType)
  {}

  AccessibilityNodeInfo() : AccessibilityNodeInfo("", NOT_EXPLORABLE) {}

  friend std::string DebugPrint(AccessibilityNodeInfo const & info)
  {
    return "(\"" + info.m_accessibilityLabel + "\":" + DebugPrint(info.m_explorationType) + ")";
  }

  std::string m_accessibilityLabel;
  ExplorationType m_explorationType;
  /* Do not add any pointers or refs here, as this struct gets copied between threads */
};
}  // namespace dp
