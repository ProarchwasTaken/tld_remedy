#pragma once
#include "data/animation.h"


namespace SpriteAnimation {
bool play(Animation *&anim, Animation *next, bool loop);
bool progress(Animation *&anim, bool loop);
}
