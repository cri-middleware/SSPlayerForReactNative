// Pins when a root player keeps ticking: `ssplayer::SsAdvances`, the rule
// `HybridSsContext::advances()` answers with and Layer 3 gates `update()` on.
//
// A wrong answer fails one of two ways, and nothing on a device says which.
// Too narrow, and a pose that should move freezes: a source laid on track 0
// with `ss_runtime_add_track_source` runs on after track 0's own animation
// finishes, but a rule that reads only each track's main source stops ticking
// the player the moment track 0 ends. Too wide, and a player whose pose cannot
// change redraws every frame: a cleared track, a silenced one, or one weighted
// to nothing.
//
// Each case lays a stack, plays it until track 0 has finished, then compares
// the rule against what the Brain itself does on the next ticks: whether a
// source other than track 0's main one still moves its playhead.
//
// With it `ssplayer::SsSlotDelta`, the time a tick gives the effect and instance
// slots: an independent child has to stop with track 0, and a slot runs it on
// whatever it is given. Read after the update instead of before, the children
// lose the tick track 0 finishes on; read off the clock instead of track 0, they
// run on under an overlay.
//
// And what a held player does, run through `HeldPlayer`, which makes the calls
// `HybridSsContext` makes in the order it makes them. Paused or stopped right
// after `play()`, a player shows its start frame and fires none of its events:
// the Brain reports them on the first update after `resume()`, and none if a
// stop comes first. A player that ticked while held, or read the event list
// without an update, would fire them early or twice. Moved while paused,
// stopped or finished, a player draws the frame it lands on, and so do the
// instance children that follow its frame: without the slots' step at elapsed
// time 0 after the move, they stay where the parent was.
//
// Usage: ssmotion_check [ssab] [once-animation] [loop-animation]
//   ssab            default: example/assets/ss/Ringo/Ringo.ssab
//   once-animation  default: attack1 — track 0's, played once; the shorter the faster
//   loop-animation  default: wait1 — laid on top, looping forever
// The held cases read their own packs, which have the keys and instances Ringo
// lacks: overall/UserData, Signal and Sound, and overall/Instance.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "SsAnimeBinary.hpp"
#include "SsInstance.hpp"
#include "ssruntime.h"
// After `ssruntime.h`, which it needs and does not include.
#include "SsTick.hpp"

namespace {

constexpr float kDeltaMs = 33.0f;
/// Long enough for any fixture animation to play once at 33 ms a tick.
constexpr int kMaxTicks = 10000;

int gFailures = 0;

void Fail(const std::string& message) {
  ++gFailures;
  std::fflush(stdout);
  std::fprintf(stderr, "FAIL: %s\n", message.c_str());
}

void Expect(bool actual, bool expected, const std::string& what) {
  std::printf("    %-58s %s\n", what.c_str(), actual ? "true" : "false");
  if (actual != expected) Fail(what + ": expected " + (expected ? "true" : "false"));
}

std::vector<uint8_t> ReadFile(const std::string& path) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) return {};
  std::fseek(file, 0, SEEK_END);
  const long size = std::ftell(file);
  std::fseek(file, 0, SEEK_SET);
  std::vector<uint8_t> bytes(size > 0 ? static_cast<size_t>(size) : 0);
  const size_t read = bytes.empty() ? 0 : std::fread(bytes.data(), 1, bytes.size(), file);
  std::fclose(file);
  if (read != bytes.size()) return {};
  return bytes;
}

struct Fixture {
  void* resource = nullptr;
  const char* once = nullptr;
  const char* loop = nullptr;
};

/// A context with `once` on track 0, set to play a single time.
void* Begin(const Fixture& fx) {
  void* ctx = ss_runtime_create();
  if (ctx == nullptr || !ss_runtime_bind_resource(ctx, fx.resource) ||
      !ss_runtime_setup_animation(ctx, fx.once) || !ss_runtime_set_track_loop_count(ctx, 0, 1)) {
    Fail(std::string("cannot set up '") + fx.once + "'");
    if (ctx != nullptr) ss_runtime_destroy(ctx);
    return nullptr;
  }
  return ctx;
}

/// Plays until track 0 has finished. False if it never does.
bool PlayOut(void* ctx) {
  ss_runtime_play(ctx);
  for (int tick = 0; tick < kMaxTicks; ++tick) {
    if (ss_runtime_is_finished(ctx)) return true;
    ss_runtime_update(ctx, kDeltaMs);
  }
  Fail("track 0 never finished");
  return false;
}

/// Whether `source`'s playhead moves over the next few ticks.
bool SourceMoves(void* ctx, uint32_t source) {
  const float before = ss_runtime_get_source_frame(ctx, source);
  for (int tick = 0; tick < 3; ++tick) ss_runtime_update(ctx, kDeltaMs);
  return ss_runtime_get_source_frame(ctx, source) != before;
}

void CaseTrack0Source(const Fixture& fx) {
  std::printf("  a source added to track 0 runs on after track 0 finishes\n");
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  const uint32_t source = ss_runtime_add_track_source(ctx, 0, fx.loop, 0.5f);
  if (source == SS_RUNTIME_INVALID_HANDLE) {
    Fail(std::string("cannot add '") + fx.loop + "' to track 0");
  } else if (PlayOut(ctx)) {
    Expect(ss_runtime_is_stack_in_motion(ctx), true, "the Brain: stack in motion");
    Expect(ssplayer::SsAdvances(ctx), true, "advances");
    Expect(SourceMoves(ctx, source), true, "the Brain: the added source moves");
  }
  ss_runtime_destroy(ctx);
}

/// `still` lays `loop` on track 1 and then silences it some way.
void CaseStill(const Fixture& fx, const char* what, bool (*still)(void* ctx, uint32_t main)) {
  std::printf("  %s\n", what);
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  if (!ss_runtime_set_track_animation(ctx, 1, fx.loop)) {
    Fail(std::string("cannot lay '") + fx.loop + "' on track 1");
  } else if (!still(ctx, ss_runtime_get_track_main_source(ctx, 1))) {
    Fail(std::string(what) + ": the call failed");
  } else if (PlayOut(ctx)) {
    Expect(ssplayer::SsAdvances(ctx), false, "advances");
  }
  ss_runtime_destroy(ctx);
}

void CaseHeard(const Fixture& fx) {
  std::printf("  a heard overlay runs on after track 0 finishes, and a pause holds it\n");
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  if (!ss_runtime_set_track_animation(ctx, 1, fx.loop)) {
    Fail(std::string("cannot lay '") + fx.loop + "' on track 1");
  } else if (PlayOut(ctx)) {
    Expect(ssplayer::SsAdvances(ctx), true, "advances");
    ss_runtime_pause(ctx);
    Expect(ssplayer::SsAdvances(ctx), false, "advances, paused");
    ss_runtime_resume(ctx);
    Expect(ssplayer::SsAdvances(ctx), true, "advances, resumed");
    ss_runtime_stop(ctx);
    Expect(ssplayer::SsAdvances(ctx), false, "advances, stopped");
  }
  ss_runtime_destroy(ctx);
}

void CaseFadeOut(const Fixture& fx) {
  std::printf("  an overlay faded out after track 0 finishes stops on the fade's last tick\n");
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  if (!ss_runtime_set_track_animation(ctx, 1, fx.loop)) {
    Fail(std::string("cannot lay '") + fx.loop + "' on track 1");
  } else if (PlayOut(ctx) && ss_runtime_fade_track(ctx, 1, 0.0f, 4 * kDeltaMs)) {
    // Read before each update, as Layer 3 does: the tick that completes the
    // fade is still sent, and is the one that draws the track at alpha 0.
    int ticked = 0;
    while (ticked < 100 && ssplayer::SsAdvances(ctx)) {
      ss_runtime_update(ctx, kDeltaMs);
      ++ticked;
    }
    Expect(ticked == 4, true, "ticked exactly the fade's 4 ticks");
    Expect(ss_runtime_get_track_alpha(ctx, 1) == 0.0f, true, "the last tick reached alpha 0");
  }
  ss_runtime_destroy(ctx);
}

void CasePlaying(const Fixture& fx) {
  std::printf("  track 0 still playing: a pause or a stop holds it\n");
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  ss_runtime_play(ctx);
  Expect(ssplayer::SsAdvances(ctx), true, "advances");
  ss_runtime_pause(ctx);
  Expect(ssplayer::SsAdvances(ctx), false, "advances, paused");
  ss_runtime_stop(ctx);
  Expect(ssplayer::SsAdvances(ctx), false, "advances, stopped");
  ss_runtime_destroy(ctx);
}

void CaseSlotDelta(const Fixture& fx) {
  std::printf("  the slots get a tick's time only while track 0 plays\n");
  void* ctx = Begin(fx);
  if (ctx == nullptr) return;
  const auto timed = [ctx] { return ssplayer::SsSlotDelta(ctx, kDeltaMs) == kDeltaMs; };
  const auto held = [ctx] { return ssplayer::SsSlotDelta(ctx, kDeltaMs) == 0.0f; };
  if (!ss_runtime_set_track_animation(ctx, 1, fx.loop)) {
    Fail(std::string("cannot lay '") + fx.loop + "' on track 1");
    ss_runtime_destroy(ctx);
    return;
  }
  Expect(held(), true, "held before the first play");
  ss_runtime_play(ctx);
  Expect(timed(), true, "timed, playing");
  ss_runtime_pause(ctx);
  Expect(held(), true, "held, paused");
  ss_runtime_resume(ctx);
  Expect(timed(), true, "timed, resumed");

  // Read before each update, as `HybridSsContext::update()` does.
  bool lastTimed = false;
  for (int tick = 0; tick < kMaxTicks && !ss_runtime_is_finished(ctx); ++tick) {
    lastTimed = timed();
    ss_runtime_update(ctx, kDeltaMs);
  }
  Expect(ss_runtime_is_finished(ctx), true, "the Brain: track 0 finished");
  Expect(lastTimed, true, "timed, the tick track 0 finishes on");
  Expect(ssplayer::SsAdvances(ctx), true, "advances, on the overlay");
  Expect(held(), true, "held, from the next tick on");

  ss_runtime_play(ctx);
  Expect(timed(), true, "timed, played again");
  ss_runtime_stop(ctx);
  Expect(held(), true, "held, stopped");
  ss_runtime_destroy(ctx);
}

// --- a held player ----------------------------------------------------------

/// A pack the held cases read, with the reader that resolves its events.
struct Pack {
  std::vector<uint8_t> bytes;
  void* resource = nullptr;
  std::string animation;

  explicit Pack(const char* path) : bytes(ReadFile(path)) {
    const sscore::SsAnimeBinaryView view(bytes.data(), bytes.size());
    if (!view.valid() || view.animationCount() == 0) {
      Fail(std::string("cannot read ") + path + " — run: pnpm run deploy-examples");
      return;
    }
    resource = ss_resource_create_copy(bytes.data(), bytes.size());
    animation = std::string(view.animationName(0));
  }
  ~Pack() {
    if (resource != nullptr) ss_resource_destroy(resource);
  }
  Pack(const Pack&) = delete;
  Pack& operator=(const Pack&) = delete;

  sscore::SsAnimeBinaryView view() const { return {bytes.data(), bytes.size()}; }
};

/// An instance child on the parent's own pack, as `HybridSsContext` builds one.
class HeldChild final : public sscore::SsInstanceChild {
 public:
  HeldChild(void* resource, const std::string& animation) {
    ctx_ = ss_runtime_create();
    if (ctx_ != nullptr && (!ss_runtime_bind_resource(ctx_, resource) ||
                            !ss_runtime_setup_animation(ctx_, animation.c_str()))) {
      ss_runtime_destroy(ctx_);
      ctx_ = nullptr;
    }
  }
  ~HeldChild() override {
    if (ctx_ != nullptr) ss_runtime_destroy(ctx_);
  }
  bool ok() const { return ctx_ != nullptr; }

  void* instanceContext() const override { return ctx_; }
  void instancePlay(float frame) override { ss_runtime_play_with_start_frame(ctx_, frame); }
  void instanceStop() override { ss_runtime_stop(ctx_); }
  void instanceResetSlots() override {}
  void instanceStepSlots(float, float, bool) override {}

 private:
  void* ctx_ = nullptr;
};

/// `HybridSsContext` and Layer 3's `advance()` without Nitro or Skia: the Brain
/// calls they make, in their order. A copy, so a change there is not seen here
/// until it is made here too.
class HeldPlayer {
 public:
  HeldPlayer(const Pack& pack, const char* animation) {
    ctx_ = ss_runtime_create();
    if (ctx_ == nullptr || !ss_runtime_bind_resource(ctx_, pack.resource) ||
        !ss_runtime_setup_animation(ctx_, animation)) {
      Fail(std::string("cannot set up '") + animation + "'");
      return;
    }
    void* resource = pack.resource;
    instances_.build(pack.view(), [resource](const sscore::SsInstancePart& part) {
      auto* child = new HeldChild(resource, part.animeName);
      if (child->ok()) return static_cast<sscore::SsInstanceChild*>(child);
      delete child;
      return static_cast<sscore::SsInstanceChild*>(nullptr);
    });
    instances_.reset();
    resync();
  }
  ~HeldPlayer() {
    instances_.release();
    if (ctx_ != nullptr) ss_runtime_destroy(ctx_);
  }
  HeldPlayer(const HeldPlayer&) = delete;
  HeldPlayer& operator=(const HeldPlayer&) = delete;

  bool ok() const { return ctx_ != nullptr; }
  void* ctx() const { return ctx_; }
  float frameNo() const { return frameNo_; }
  const std::vector<sscore::SsInstanceState>& instances() const { return instances_.states(); }

  void play() {
    ss_runtime_play(ctx_);
    instances_.reset();
    resync();
  }
  void playFrom(float frameNo) {
    ss_runtime_play_with_start_frame(ctx_, frameNo);
    instances_.reset();
    resync();
  }
  void seek(float frameNo) {
    ss_runtime_set_frame_no(ctx_, frameNo);
    resync();
  }
  bool setSection(int32_t startFrame, int32_t endFrame) {
    if (!ss_runtime_set_animation_section(ctx_, startFrame, endFrame)) return false;
    resync();
    return true;
  }
  /// After a track or source call that succeeded.
  void tracksChanged() {
    frameNo_ = ss_runtime_get_frame_no(ctx_);
    stale_ = true;
  }
  /// After a part override.
  void markStale() { stale_ = true; }
  /// Before a read or a draw.
  void refreshIfStale() {
    if (!stale_) return;
    build();
    instances_.step(ctx_, frameNo_, 0.0f, false);
  }

  /// One frame of the view's clock: whether the player ran an update. The
  /// events are read only after one, as `advance()` reads them.
  bool tick(float dtMilliseconds) {
    if (!ssplayer::SsAdvances(ctx_)) {
      refreshIfStale();
      return false;
    }
    const float slotDt = ssplayer::SsSlotDelta(ctx_, dtMilliseconds);
    frameNo_ = ss_runtime_update(ctx_, dtMilliseconds);
    build();
    instances_.step(ctx_, frameNo_, slotDt, ss_runtime_just_looped(ctx_));
    return true;
  }

 private:
  void resync() {
    frameNo_ = ss_runtime_get_frame_no(ctx_);
    build();
    instances_.step(ctx_, frameNo_, 0.0f, false);
  }
  void build() {
    stale_ = false;
    const unsigned char* data = nullptr;
    size_t length = 0;
    ss_runtime_get_frame_data(ctx_, std::floor(frameNo_), &data, &length);
  }

  void* ctx_ = nullptr;
  sscore::SsInstanceSlots instances_;
  float frameNo_ = 0.0f;
  bool stale_ = false;
};

enum class Kind { UserData, Audio, Signal };

/// The keys of `kind` the last update reported, as `getUserDataEvents()` and
/// its two siblings resolve them; `frame` gets the frame of the last one.
int Reported(void* ctx, const sscore::SsAnimeBinaryView& view, Kind kind, int32_t* frame = nullptr) {
  int keys = 0;
  const int32_t count = ss_runtime_get_passed_event_count(ctx);
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t source = ss_runtime_get_passed_event_source_handle(ctx, i);
    const ss::format::EventsPerFrame* events = view.eventsAt(
        ss_runtime_get_source_animation_index(ctx, source), ss_runtime_get_passed_event_index(ctx, i));
    if (events == nullptr) continue;
    int here = 0;
    if (kind == Kind::UserData && events->users() != nullptr) here = events->users()->size();
    if (kind == Kind::Audio && events->audios() != nullptr) here = events->audios()->size();
    if (kind == Kind::Signal && events->signals() != nullptr) {
      for (const ss::format::EventSignal* signal : *events->signals()) {
        if (signal->value() != nullptr && signal->value()->active()) ++here;
      }
    }
    if (here > 0 && frame != nullptr) *frame = events->frame_index();
    keys += here;
  }
  return keys;
}

/// What one tick fires: nothing without an update.
int Fires(HeldPlayer& player, const Pack& pack, Kind kind, float dtMilliseconds) {
  return player.tick(dtMilliseconds) ? Reported(player.ctx(), pack.view(), kind) : 0;
}

/// A part override and a track call, each rebuilding the frame without an
/// update, then the ticks a held player is given. What it fired.
int Meddle(HeldPlayer& player, const Pack& pack, Kind kind) {
  void* ctx = player.ctx();
  if (!ss_runtime_set_part_visibility_override(ctx, 0, 1, 0)) Fail("cannot hide part 0");
  player.markStale();
  player.refreshIfStale();
  if (!ss_runtime_clear_part_visibility_override(ctx, 0)) Fail("cannot show part 0");
  player.markStale();
  player.refreshIfStale();
  if (!ss_runtime_set_track_animation(ctx, 1, pack.animation.c_str())) {
    Fail("cannot lay '" + pack.animation + "' on track 1");
  }
  player.tracksChanged();
  player.refreshIfStale();
  int fired = 0;
  for (int tick = 0; tick < 3; ++tick) fired += Fires(player, pack, kind, kDeltaMs);
  return fired;
}

void CaseHeldStart(const char* path, Kind kind, const char* what) {
  std::printf("  %s: held right after play(), the start frame fires once the clock runs\n", what);
  const Pack pack(path);
  if (pack.resource == nullptr) return;
  const char* animation = pack.animation.c_str();

  // A frame carrying a key of this kind, to start on.
  int32_t keyFrame = -1;
  {
    HeldPlayer player(pack, animation);
    if (!player.ok()) return;
    player.play();
    for (int tick = 0; tick < kMaxTicks && keyFrame < 0 && !ss_runtime_is_finished(player.ctx());
         ++tick) {
      if (player.tick(kDeltaMs)) Reported(player.ctx(), pack.view(), kind, &keyFrame);
    }
  }
  if (keyFrame < 0) {
    Fail(std::string(path) + " fired no key of this kind");
    return;
  }

  {
    HeldPlayer player(pack, animation);
    player.playFrom(static_cast<float>(keyFrame));
    ss_runtime_pause(player.ctx());
    int fired = 0;
    for (int tick = 0; tick < 3; ++tick) fired += Fires(player, pack, kind, kDeltaMs);
    fired += Meddle(player, pack, kind);
    Expect(fired == 0, true, "paused, overridden and re-tracked: fired nothing");
    Expect(player.frameNo() == static_cast<float>(keyFrame), true, "paused: shows the start frame");
    ss_runtime_resume(player.ctx());
    Expect(Fires(player, pack, kind, 0.0f) > 0, true, "resumed: the first tick fires the start");
    Expect(Fires(player, pack, kind, 0.0f) == 0, true, "the next tick does not fire it again");
  }
  {
    HeldPlayer player(pack, animation);
    player.playFrom(static_cast<float>(keyFrame));
    ss_runtime_stop(player.ctx());
    int fired = 0;
    for (int tick = 0; tick < 3; ++tick) fired += Fires(player, pack, kind, kDeltaMs);
    fired += Meddle(player, pack, kind);
    ss_runtime_resume(player.ctx());
    for (int tick = 0; tick < 3; ++tick) fired += Fires(player, pack, kind, kDeltaMs);
    Expect(fired == 0, true, "stopped, overridden, re-tracked and resumed: fired nothing");
    player.playFrom(static_cast<float>(keyFrame));
    Expect(Fires(player, pack, kind, 0.0f) > 0, true, "played again: fires its own start");
  }
}

/// Puts a fresh player into `held`: "paused", "stopped" or "finished".
bool Hold(HeldPlayer& player, const std::string& held) {
  void* ctx = player.ctx();
  if (held == "finished") ss_runtime_set_loop_count(ctx, 1);
  player.play();
  for (int tick = 0; tick < 3; ++tick) player.tick(kDeltaMs);
  if (held == "paused") ss_runtime_pause(ctx);
  if (held == "stopped") ss_runtime_stop(ctx);
  for (int tick = 0; tick < kMaxTicks && held == "finished" && !ss_runtime_is_finished(ctx); ++tick) {
    player.tick(kDeltaMs);
  }
  player.tick(kDeltaMs);
  return held != "finished" || ss_runtime_is_finished(ctx);
}

/// The children `moved` runs synced, against those of a player that heads out
/// from the frame `moved` stands on: where they belong. False if one is not
/// there; `compared` counts the ones looked at.
bool SyncedChildrenLand(const Pack& pack, const char* animation, const HeldPlayer& moved,
                        int& compared) {
  HeldPlayer fresh(pack, animation);
  fresh.playFrom(moved.frameNo());
  bool landed = true;
  for (const sscore::SsInstanceState& expected : fresh.instances()) {
    const ss_event_instance_info key =
        ss_runtime_get_active_event_instance(fresh.ctx(), expected.partIndex);
    if (key.independent || !expected.visible) continue;
    for (const sscore::SsInstanceState& actual : moved.instances()) {
      // A slot still running an independent child carries it on: a call that
      // lays an animation on track 0 restarts no child.
      if (actual.partIndex != expected.partIndex || ss_instance_slot_is_independent(actual.slot)) {
        continue;
      }
      ++compared;
      if (!actual.visible || actual.childFrame != expected.childFrame) {
        std::printf("      part %u: child at %.2f, belongs at %.2f\n", actual.partIndex,
                    actual.childFrame, expected.childFrame);
        landed = false;
      }
    }
  }
  return landed;
}

void CaseHeldMove(const char* path) {
  std::printf("  moved while held, the synced instance children land with the parent\n");
  const Pack pack(path);
  if (pack.resource == nullptr) return;
  const char* animation = pack.animation.c_str();
  constexpr float kTarget = 10.0f;

  struct Move {
    const char* what;
    /// Whether the parent lands on `kTarget`; the two that lay an animation
    /// put it where the Brain starts it.
    bool toTarget;
    bool (*run)(HeldPlayer& player, const char* animation);
  };
  const Move moves[] = {
      {"seek", true, [](HeldPlayer& p, const char*) { p.seek(kTarget); return true; }},
      {"setAnimationSection", true,
       [](HeldPlayer& p, const char*) {
         return p.setSection(static_cast<int32_t>(kTarget), ss_runtime_get_end_frame(p.ctx()));
       }},
      {"setTrackFrame(0)", true,
       [](HeldPlayer& p, const char*) {
         const bool ok = ss_runtime_set_track_frame(p.ctx(), 0, kTarget);
         p.tracksChanged();
         return ok;
       }},
      {"setSourceFrame", true,
       [](HeldPlayer& p, const char*) {
         const uint32_t main = ss_runtime_get_track_main_source(p.ctx(), 0);
         const bool ok = ss_runtime_set_source_frame(p.ctx(), main, kTarget);
         p.tracksChanged();
         return ok;
       }},
      {"setTrackAnimation(0)", false,
       [](HeldPlayer& p, const char* animation) {
         const bool ok = ss_runtime_set_track_animation(p.ctx(), 0, animation);
         p.tracksChanged();
         return ok;
       }},
      {"crossfade(0)", false,
       [](HeldPlayer& p, const char* animation) {
         const bool ok = ss_runtime_crossfade(p.ctx(), 0, animation, 4 * kDeltaMs);
         p.tracksChanged();
         return ok;
       }},
  };

  for (const char* held : {"paused", "stopped", "finished"}) {
    for (const Move& move : moves) {
      HeldPlayer player(pack, animation);
      if (!player.ok()) return;
      if (!Hold(player, held)) {
        Fail(std::string("'") + animation + "' never finished");
        return;
      }
      const std::string what = std::string(held) + ", " + move.what;
      if (!move.run(player, animation)) {
        Fail(what + ": the call failed");
        continue;
      }
      // The view's next frame: a held player runs no update, and its read or
      // draw rebuilds the frame.
      player.tick(kDeltaMs);
      if (move.toTarget) Expect(player.frameNo() == kTarget, true, what + ": the parent landed");
      int compared = 0;
      Expect(SyncedChildrenLand(pack, animation, player, compared), true,
             what + ": its synced children landed");
      if (compared == 0) Fail(what + ": no synced child to compare");
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  const char* ssabPath = argc > 1 ? argv[1] : "example/assets/ss/Ringo/Ringo.ssab";
  Fixture fx;
  fx.once = argc > 2 ? argv[2] : "attack1";
  fx.loop = argc > 3 ? argv[3] : "wait1";

  const std::vector<uint8_t> ssab = ReadFile(ssabPath);
  if (ssab.empty()) {
    std::fprintf(stderr, "cannot read %s\n", ssabPath);
    return 1;
  }
  const sscore::SsAnimeBinaryView view(ssab.data(), ssab.size());
  if (!view.valid()) {
    std::fprintf(stderr, "%s failed .ssab verification\n", ssabPath);
    return 1;
  }
  bool haveOnce = false;
  bool haveLoop = false;
  for (uint32_t i = 0; i < view.animationCount(); ++i) {
    haveOnce = haveOnce || view.animationName(i) == fx.once;
    haveLoop = haveLoop || view.animationName(i) == fx.loop;
  }
  if (!haveOnce || !haveLoop) {
    std::fprintf(stderr, "%s has no '%s' or '%s'; it has:\n", ssabPath, fx.once, fx.loop);
    for (uint32_t i = 0; i < view.animationCount(); ++i) {
      const std::string_view name = view.animationName(i);
      std::fprintf(stderr, "  %.*s\n", static_cast<int>(name.size()), name.data());
    }
    return 1;
  }

  fx.resource = ss_resource_create_copy(ssab.data(), ssab.size());
  if (fx.resource == nullptr) {
    std::fprintf(stderr, "ss_resource_create_copy failed for %s\n", ssabPath);
    return 1;
  }

  std::printf("%s: '%s' once on track 0, '%s' looping on top\n", ssabPath, fx.once, fx.loop);
  CasePlaying(fx);
  CaseSlotDelta(fx);
  CaseTrack0Source(fx);
  CaseHeard(fx);
  CaseFadeOut(fx);
  CaseStill(fx, "a cleared overlay does not keep the player ticking",
            [](void* ctx, uint32_t) { return ss_runtime_clear_track(ctx, 1); });
  CaseStill(fx, "a silenced overlay (alpha 0) does not keep the player ticking",
            [](void* ctx, uint32_t) { return ss_runtime_set_track_alpha(ctx, 1, 0.0f); });
  CaseStill(fx, "an overlay weighted to 0 does not keep the player ticking",
            [](void* ctx, uint32_t main) { return ss_runtime_set_source_weight(ctx, main, 0.0f); });

  ss_resource_destroy(fx.resource);

  std::printf("a held player\n");
  CaseHeldStart("example/assets/ss/overall/UserData.ssab", Kind::UserData, "onUserData");
  CaseHeldStart("example/assets/ss/overall/Sound.ssab", Kind::Audio, "onAudio");
  CaseHeldStart("example/assets/ss/overall/Signal.ssab", Kind::Signal, "onSignal");
  CaseHeldMove("example/assets/ss/overall/Instance.ssab");

  if (gFailures > 0) {
    std::fprintf(stderr, "ssmotion_check: %d failure(s)\n", gFailures);
    return 1;
  }
  std::printf("ssmotion_check: ok\n");
  return 0;
}
