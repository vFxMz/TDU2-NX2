/**
 * @brief  Makes the controls screens match the Switch: button names and what each button does.
 *
 * The labels are plain text in the menu's layout and in the widgets made from it, somewhere in the
 * guest's physical memory. A low-priority thread walks that memory a piece at a time; a label is
 * changed only when it stands on its own (a zero byte after it), never inside a sentence.
 *
 * @license BSD 3-Clause License
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

#if defined(__SWITCH__)
#include <switch.h>
#include <atomic>
#include <chrono>
#include <thread>
#endif

namespace tdu2_labels {

// What the port writes for "Gear down/Cancel". A longer text is cut off on screen.
constexpr char kGearDown[] = "Gear dn/[Hold]Reset";

// Changes the labels that start in [from, to) of `memory` (`size` bytes). Returns how many.
inline size_t Rename(uint8_t* memory, size_t size, size_t from, size_t to) {
  size_t changed = 0;
  for (size_t at = from; at < to && at + 5 <= size;) {
    const void* found = std::memchr(memory + at, '[', to - at);
    if (!found) break;
    uint8_t* label = static_cast<uint8_t*>(const_cast<void*>(found));
    const size_t i = size_t(label - memory);
    at = i + 1;
    if (i + 5 > size || label[4]) continue;
    // A widget has room after its text, a layout record only the four bytes.
    bool room = i + 12 <= size;
    for (size_t k = 5; room && k < 12; ++k) room = !label[k];
    const char* name = nullptr;
    if (!std::memcmp(label, "[LT]", 4)) {
      name = "[ZL]";
    } else if (!std::memcmp(label, "[RT]", 4)) {
      name = "[ZR]";
    } else if (!std::memcmp(label, "[RB]", 4)) {
      name = "[R]\0";
    } else if (!std::memcmp(label, "[LB]", 4)) {
      name = "[L] ";  // right-aligned on screen: the space moves it next to "Rear view"
    } else if (!std::memcmp(label, "[L] ", 4) && room) {
      name = "[L] ";
    } else {
      continue;
    }
    std::memcpy(label, name, 4);
    if (room && !std::memcmp(name, "[L] ", 4)) label[4] = ' ';  // one more space fits here
    ++changed;
  }
  return changed;
}

// The action names around the drawing. The port gives the buttons by letter, the lines point where
// Xbox has them, so two names change place. English only: other languages do not match and stay.
// Entries are found by their key name (the text 0x30 after it).
inline size_t RenameActions(uint8_t* memory, size_t size, size_t from, size_t to) {
  struct Entry { const char* key; const char* was; const char* now; };
  static constexpr Entry kEntries[] = {{"m_HandBrake_", "Hand brake", "Gear up"},
                                       {"m_GearUp_", "Gear up", "Hand brake"}};
  constexpr size_t kEntryText = 0x30, kEntryRoom = 16;
  size_t changed = 0;
  for (size_t at = from; at < to && at < size;) {
    const void* found = std::memchr(memory + at, 'm', (to < size ? to : size) - at);
    if (!found) break;
    const size_t i = size_t(static_cast<const uint8_t*>(found) - memory);
    at = i + 1;
    for (const Entry& e : kEntries) {
      const size_t key = std::strlen(e.key) + 1;
      if (i + kEntryText + kEntryRoom > size || std::memcmp(memory + i, e.key, key)) continue;
      // Build 27 showed "Hand br": the game can end the text at its old length after it was
      // changed. A text cut there is ours too and is written again.
      uint8_t* text = memory + i + kEntryText;
      const size_t old = std::strlen(e.was), now = std::strlen(e.now);
      const bool cut = now > old && !text[old] && !std::memcmp(text, e.now, old);
      if (!std::memcmp(text, e.was, old + 1) || cut) {
        std::memset(text, 0, kEntryRoom);
        std::memcpy(text, e.now, now);
        ++changed;
      }
    }
  }
  return changed;
}

// The guest is big-endian.
inline uint32_t Load32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
inline void Store32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

// The menu's data, loaded when the game starts, is what the controls pages are made from, so a
// change there shows the first time a page is opened. A widget's record there holds the name of
// the text it shows ("/:m_valid_enter_"), a zero, four zeros, the text to show if the name is
// unknown and a zero. A name may change length only if that second text gives or takes the same
// number of bytes: nothing outside the record may move.
struct Record {
  size_t at = 0;         // of the name
  std::string fallback;  // the second text
};

// The record that names `name` at the first place in [from, to) of `memory`.
inline bool FindRecord(const uint8_t* memory, size_t size, size_t from, size_t to,
                       const char* name, Record& record) {
  const size_t length = std::strlen(name) + 1;
  for (size_t at = from; at < to && at + length + 4 + 0x80 <= size; ++at) {
    const void* found = std::memchr(memory + at, '/', to - at);
    if (!found) return false;
    at = size_t(static_cast<const uint8_t*>(found) - memory);
    if (at + length + 4 + 0x80 > size) return false;
    const uint8_t* text = memory + at + length + 4;
    if (std::memcmp(memory + at, name, length) || Load32(memory + at + length) != 0 || !*text) {
      continue;
    }
    const void* end = std::memchr(text, 0, 0x80);
    if (!end) continue;
    record.at = at;
    record.fallback.assign(reinterpret_cast<const char*>(text),
                           static_cast<const char*>(end));
    return true;
  }
  return false;
}

inline void WriteRecord(uint8_t* memory, size_t at, const char* name, const std::string& fallback) {
  const size_t length = std::strlen(name) + 1;
  std::memcpy(memory + at, name, length);
  std::memset(memory + at + length, 0, 4);
  std::memcpy(memory + at + length + 4, fallback.c_str(), fallback.size() + 1);
}

// Gives the widgets of the controls pages other names; the texts stay as they are, so no other
// screen changes. There is a copy of each page per language. A changed page no longer matches.
inline size_t RenameRecords(uint8_t* memory, size_t size, size_t from, size_t to) {
  static constexpr char kGear[] = "/:m_geardown_cancel_", kEnter[] = "/:m_valid_enter_",
                        kExit[] = "/:m_exit_cancel_", kTrack[] = "/:m_HoldBackOnTrack_";
  static_assert(sizeof(kGear) == sizeof(kTrack) && sizeof(kEnter) == sizeof(kExit));
  constexpr size_t kPage = 0x400, kPair = 0x80;
  size_t changed = 0;
  Record first, second, third;
  for (size_t at = from; FindRecord(memory, size, at, to, kGear, first); at = first.at + 1) {
    // Driving controls: A (on the right) confirms, B (below) is gear down and the car reset. The
    // upper line on the right then asks for "Back on track", whose text is emptied below.
    const size_t end = std::min(first.at + kPage, size);
    Record next;
    const size_t limit = FindRecord(memory, size, first.at + 1, end, kGear, next) ? next.at : end;
    if (!FindRecord(memory, size, first.at, limit, kTrack, second) ||
        !FindRecord(memory, size, first.at, limit, kEnter, third) || third.fallback.size() < 4) {
      continue;
    }
    WriteRecord(memory, first.at, kTrack, first.fallback);
    WriteRecord(memory, second.at, kEnter, second.fallback + "    ");
    WriteRecord(memory, third.at, kGear, third.fallback.substr(0, third.fallback.size() - 4));
    ++changed;
  }
  for (size_t at = from; FindRecord(memory, size, at, to, kExit, first); at = first.at + 1) {
    // Avatar controls: A and B change place.
    if (!FindRecord(memory, size, first.at, std::min(first.at + kPair, size), kEnter, second)) {
      continue;
    }
    WriteRecord(memory, first.at, kEnter, first.fallback);
    WriteRecord(memory, second.at, kExit, second.fallback);
    ++changed;
  }
  // The text of "Back on track", in the menu's data it follows a type tag.
  static constexpr char kBack[] = "[hold] Back on track";
  for (size_t at = from; at < to && at < size; ++at) {
    const void* found = std::memchr(memory + at, '[', (to < size ? to : size) - at);
    if (!found) break;
    at = size_t(static_cast<const uint8_t*>(found) - memory);
    if (at >= 4 && at + sizeof(kBack) <= size && Load32(memory + at - 4) == 0x23 &&
        !std::memcmp(memory + at, kBack, sizeof(kBack))) {
      memory[at] = 0;
      ++changed;
    }
  }
  return changed;
}

// "Gear down/Cancel" has no room to grow: what points at it is given the port's own text, at the
// guest address `address`. `seen` keeps, between calls, where the game's copies are.
inline size_t LengthenGearDown(uint8_t* memory, size_t size, size_t from, size_t to,
                               uint32_t address, std::vector<size_t>& seen) {
  static constexpr char kWas[] = "Gear down/Cancel";
  const auto is_was = [&](size_t i) {
    return i + sizeof(kWas) <= size && !std::memcmp(memory + i, kWas, sizeof(kWas));
  };
  // In the menu's data the text follows a type tag.
  for (size_t at = from; at < to && at < size;) {
    const void* found = std::memchr(memory + at, 'G', (to < size ? to : size) - at);
    if (!found) break;
    const size_t i = size_t(static_cast<const uint8_t*>(found) - memory);
    at = i + 1;
    if (i >= 4 && Load32(memory + i - 4) == 0x23 && is_was(i) &&
        std::find(seen.begin(), seen.end(), i) == seen.end() && seen.size() < 8) {
      seen.push_back(i);
    }
  }
  size_t changed = 0;
  const size_t length = std::strlen(kGearDown);
  for (size_t at = (from + 3) & ~size_t(3); at < to && at + 4 <= size; at += 4) {
    if ((memory[at] & 0xE0) != 0xA0) continue;
    const uint32_t old = Load32(memory + at);
    const size_t target = old & 0x1FFFFFFF;
    if (std::find(seen.begin(), seen.end(), target) == seen.end() || !is_was(target)) continue;
    Store32(memory + at, address);
    // A string object also holds where its text ends.
    if (at + 28 <= size && Load32(memory + at + 16) == old + sizeof(kWas) - 1) {
      Store32(memory + at + 16, address + uint32_t(length));
      Store32(memory + at + 24, address + uint32_t(length) + 1);
    }
    ++changed;
  }
  return changed;
}

#if defined(__SWITCH__)
// `physical` is the guest's 512 MB of physical memory, committed for the whole run. A full pass
// takes about six seconds. `gear_down` is the guest address of a copy of kGearDown.
inline void Start(uint8_t* physical, uint32_t gear_down) {
  static std::atomic<bool> started{false};
  if (started.exchange(true)) return;
  std::thread([physical, gear_down] {
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x3B);
    constexpr size_t kSize = size_t(512) << 20, kPiece = size_t(4) << 20;
    std::vector<size_t> seen;
    for (size_t at = 0;; at = (at + kPiece) % kSize) {
      Rename(physical, kSize, at, at + kPiece);
      RenameActions(physical, kSize, at, at + kPiece);
      RenameRecords(physical, kSize, at, at + kPiece);
      if (gear_down) LengthenGearDown(physical, kSize, at, at + kPiece, gear_down, seen);
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }).detach();
}
#endif

}  // namespace tdu2_labels
