#include <cassert>
#include <cstddef>
#include "game.h"
#include "data/animation.h"
#include "utils/animation.h"
#include <plog/Log.h>


bool SpriteAnimation::play(Animation *&anim, Animation *next, bool loop) {
  bool new_animation = anim != next && next != NULL;
  if (new_animation) {
    anim = next;
    anim->current = anim->frames.begin();
    anim->frame_clock = 0.0;
  }

  assert(!anim->frames.empty());
  if (anim->frames.size() == 1) {
    return false;
  }

  anim->frame_clock += Game::deltaTime() / anim->frame_duration;
  bool progressed = false;

  if (anim->frame_clock >= 1.0) {
    progressed = progress(anim, loop);
  } 

  return progressed;
}

bool SpriteAnimation::progress(Animation *&anim, bool loop) {
  anim->frame_clock = 0.0;
  anim->current++;

  if (anim->current != anim->frames.end()) {
    return true;
  }

  if (loop) {
    anim->current = anim->frames.begin();
    return true;
  }
  else {
    anim->current--;
    return false;
  }
}
