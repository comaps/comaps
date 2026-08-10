#pragma once

#include <string>

#include "base/string_utils.hpp"

namespace dp
{
enum ExplorationType
{
  // Ignore for accessibility.
  NOT_EXPLORABLE = 0,
  // Always read the label when the user goes nearby
  ANNOUNCE_LABEL_ALWAYS = 1,
  // Play tone or vibration signal to help the user home to the location of this overlay
  SIGNAL_HOMING_EXPLORATION = 2,
  SIGNAL_HOMING_SEARCH = 4,
  SIGNAL_HOMING_SELECTION = 6,
  SIGNAL_HOMING_ROUTING = 8,
  /* unused homing modes 10, 12, 14 */
  // next general-purpose flag = 16
};

constexpr ExplorationType operator|(ExplorationType a, ExplorationType b)
{
  return static_cast<ExplorationType>(static_cast<int>(a) | static_cast<int>(b));
}

constexpr ExplorationType ExplorationType_MASK_FOCUSABLE =
    ANNOUNCE_LABEL_ALWAYS | SIGNAL_HOMING_EXPLORATION;

constexpr ExplorationType ExplorationType_MASK_HOMING =
    SIGNAL_HOMING_EXPLORATION |
    SIGNAL_HOMING_SEARCH |
    SIGNAL_HOMING_SELECTION |
    SIGNAL_HOMING_ROUTING;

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
    return "(\"" + info.m_accessibilityLabel + "\":" + strings::to_string(info.m_explorationType);
  }

  std::string m_accessibilityLabel;
  ExplorationType m_explorationType;
  /* Do not add any pointers or refs here, as this struct gets copied between threads */
};
}  // namespace dp
