/**
 * @brief  Writes the Switch names over the Xbox ones ([LT] [RT] [LB] [RB]) on the controls screen.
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

#if defined(__SWITCH__)
#include <switch.h>
#include <atomic>
#include <chrono>
#include <thread>
#endif

namespace tdu2_labels {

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
// Xbox has them, so some names change place. English only: other languages do not match and stay.
// Entries are found by their key name (the text 0x30 after it), page texts by their type tag.
inline size_t RenameActions(uint8_t* memory, size_t size, size_t from, size_t to) {
  struct Entry { const char* key; const char* was; const char* now; };
  static constexpr Entry kEntries[] = {{"m_HandBrake_", "Hand brake", "Gear up"},
                                       {"m_GearUp_", "Gear up", "Hand brake"},
                                       {"m_valid_enter_", "Confirm/Enter", "[Hold]Car Reset"}};
  struct Page { const char* was; const char* now; };
  static constexpr Page kPages[] = {{"Gear down/Cancel", ""}, {"[hold] Back on track", "Confirm/Enter"}};
  constexpr size_t kEntryText = 0x30, kEntryRoom = 16;
  size_t changed = 0;
  const auto each = [&](char first, auto&& visit) {
    for (size_t at = from; at < to && at < size;) {
      const void* found = std::memchr(memory + at, first, (to < size ? to : size) - at);
      if (!found) break;
      const size_t i = size_t(static_cast<const uint8_t*>(found) - memory);
      at = i + 1;
      visit(i);
    }
  };
  // True when the text at `i` is `text` with its closing zero.
  const auto is = [&](size_t i, const char* text) {
    const size_t n = std::strlen(text) + 1;
    return i + n <= size && !std::memcmp(memory + i, text, n);
  };
  // Writes `now` over `room` bytes at `i`, zeros after it.
  const auto put = [&](size_t i, const char* now, size_t room) {
    std::memset(memory + i, 0, room);
    std::memcpy(memory + i, now, std::strlen(now));
    ++changed;
  };
  each('m', [&](size_t i) {
    for (const Entry& e : kEntries) {
      if (!is(i, e.key) || i + kEntryText + kEntryRoom > size) continue;
      // Build 27 showed "Hand br": the game can end the text at its old length after it was
      // changed. A text cut there is ours too and is written again.
      const size_t old = std::strlen(e.was);
      const bool cut = std::strlen(e.now) > old && !memory[i + kEntryText + old] &&
                       !std::memcmp(memory + i + kEntryText, e.now, old);
      if (is(i + kEntryText, e.was) || cut) {
        put(i + kEntryText, e.now, kEntryRoom);
      }
    }
  });
  for (const Page& page : kPages) {
    each(page.was[0], [&](size_t i) {
      static constexpr uint8_t kTag[4] = {0, 0, 0, 0x23};
      if (i >= 4 && !std::memcmp(memory + i - 4, kTag, 4) && is(i, page.was)) {
        put(i, page.now, std::strlen(page.was) + 1);
      }
    });
  }
  return changed;
}

#if defined(__SWITCH__)
// `physical` is the guest's 512 MB of physical memory, committed for the whole run. A full pass
// takes about six seconds.
inline void Start(uint8_t* physical) {
  static std::atomic<bool> started{false};
  if (started.exchange(true)) return;
  std::thread([physical] {
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x3B);
    constexpr size_t kSize = size_t(512) << 20, kPiece = size_t(4) << 20;
    for (size_t at = 0;; at = (at + kPiece) % kSize) {
      Rename(physical, kSize, at, at + kPiece);
      RenameActions(physical, kSize, at, at + kPiece);
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }).detach();
}
#endif

}  // namespace tdu2_labels
