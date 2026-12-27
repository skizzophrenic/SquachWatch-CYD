// SquachWatch-CYD -- HUMAN SENSING: is anybody there? (SENSE_CYD_APP)
//
// Every answer from the router carries a picture of the room: how loud each of
// 50 tones arrived (25 on the ESP32-C5). Nothing moving, and the picture is the same every time but
// for the radio's own noise. Somebody moving, and it changes.
//
// The radio's own noise is measured, not guessed. The pings go out in pairs, a
// millisecond or two apart. Nobody moves in a millisecond, so whatever differs
// between the two answers is noise, and that is known all the time, with
// people in the room or without. So there is no standing by for a calibration.
//
//   motion   how much the picture changed over the last second, over what the
//            noise alone would change it. 0 = noise and nothing else. Looked
//            at four times a second.
//   still    somebody sitting still breathes, and the picture sways with them,
//            too little to see in one answer. Half-second averages, about 20
//            answers each, take the noise down 20 times. Averages half a second
//            apart hardly differ for a slow sway, averages two seconds apart
//            do. Noise is the same at any distance and cancels out.
//   floors   a fan or a curtain moves too. Each measure has a floor that drops
//            to the quietest the room gets and creeps up very slowly. RECAL
//            sets them at once: step out and press it.
//
// Its own maths, written from readings recorded on the bench (2026-12-27). It
// took the place of ESP32Marauder's CsiMotionModel here, which got HUMAN
// SENSING going and still runs on the Tab5's radio.
#pragma once
#include <stddef.h>
#include <stdint.h>
#if defined(ESP_PLATFORM)
#include "sdkconfig.h"   // CONFIG_IDF_TARGET_*: every file must see the same TONES, or reset() clears past the end
#endif

class RoomSense {
 public:
#if defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ROOM_SENSE_C5)
  static const int     TONES = 25;              // the C5's readings are finer, and half as wide
#else
  static const int     TONES = 50;
#endif
  static const uint8_t MOTION_LINE = 28;        // on the 0-100 scale the screens draw
  enum State : uint8_t { STARTING, LOW_DATA, EMPTY, HERE, MOVING };

  void reset(uint32_t now);
  void recal(uint32_t now);                     // the room as it is now is an empty one: learn it, 10 s
  void add(const int8_t* iq, size_t len, int8_t rssi, uint32_t at);
  bool tick(uint32_t now);                      // true four times a second, when the numbers are new

  State    state() const { return state_; }
  uint8_t  score() const { return score_; }     // 0-100, MOTION_LINE is the line
  uint8_t  percent(uint32_t now) const;         // of getting ready, or of a RECAL; 100 = running
  bool     learning() const { return calAt_ != 0; }
  uint16_t rate() const { return rate_; }
  int8_t   rssi() const { return rssi_; }
  uint8_t  trust() const;                       // 0-100
  float    motion() const { return motion_; }
  float    still() const { return still_; }
  float    motionFloor() const { return floorM_; }
  float    stillFloor() const { return floorS_; }

 private:
  static const int BLOCKS = 4, HALVES = 5;      // the last second in quarters; two seconds of half-second averages
  struct Block { float sum[TONES]; float sq; uint16_t n; };
  void closeQuarter(uint32_t now);
  void closeHalf();

  Block    b_[BLOCKS];
  float    last_[TONES];
  float    half_[HALVES][TONES], acc_[TONES];
  float    noise_, motion_, still_, floorM_, floorS_, slow_, calM_, calS_;
  uint32_t lastAt_, quarterAt_, startedAt_, calAt_, movedAt_, hereAt_;
  uint16_t pairs_, accN_, rate_, calN_, slowN_;
  uint8_t  bi_, hi_, hn_, quarters_, score_, over_, hereFor_;
  int8_t   rssi_;
  bool     haveLast_, evenQuarter_, wild_;
  State    state_;
};
