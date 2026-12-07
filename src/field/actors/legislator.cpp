#include <cassert>
#include <raylib.h>
#include <raymath.h>
#include "enums.h"
#include "game.h"
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "utils/animation.h"
#include "system/sprite_atlas.h"
#include "scenes/field.h"
#include "field/system/camera.h"
#include "field/actors/legislator.h"
#include <plog/Log.h>

SpriteAtlas LegislatorActor::atlas("actors", "legislator_actor");


LegislatorActor::LegislatorActor(LegisActorData &data) : 
  EnemyActor("Legislator", ActorType::LEGISLATOR, data.position, RIGHT, 
             data.object_id, data.troop_id)
{
  speed = data.speed;
  interval = data.interval;
  range = data.range;

  anim_raise.frame_duration = speed / 3;

  bounding_box.scale = {48, 40};
  bounding_box.offset = {-24, -36};
  collis_box.scale = {8, 20};
  collis_box.offset = {-4, -16};
  rectExCorrection(bounding_box, collis_box);

  atlas.use();
  sprite = &atlas.sprites[0];
}

LegislatorActor::~LegislatorActor() {
  atlas.release();
}

void LegislatorActor::update() {
  if (scanning) {
    scanningLogic();
  }
  else {
    raisingAnimation();
  }
}

void LegislatorActor::raisingAnimation() {
  if (interval_clock < 1.0) {
    interval_clock += Game::deltaTime() / interval;
    return;
  }

  bool progressed = SpriteAnimation::play(animation, &anim_raise, true);
  sprite = &atlas.sprites[*animation->current];

  bool first_frame = animation->current == animation->frames.begin();
  bool looped = progressed && first_frame;

  if (looped) {
    startScan();
  }
}

void LegislatorActor::startScan() {
  scanning = true;
  interval_clock = 0.0;

  Rectangle *area = &FieldCamera::screen_area;
  if (CheckCollisionRecs(bounding_box.rect, *area)) {
    FieldScene::sfx.play("enemy_scan");
  }
}

void LegislatorActor::scanningLogic() {
  scan_clock += Game::deltaTime() / scan_time;
  scan_clock = Clamp(scan_clock, 0.0, 1.0);

  if (scan_clock >= 1.0) {
    scanning = false;
    scan_clock = 0.0;
  }
}

void LegislatorActor::draw() {
  assert(sprite != NULL);
  assert(direction != DOWN || direction != UP);

  if (scanning) {
    drawDetectionRing();
  }

  Rectangle source = *sprite;
  source.width = source.width * direction;
  DrawTexturePro(atlas.sheet, source, bounding_box.rect, {0, 0}, 0, 
                 WHITE);

  if (emote != NULL) {
    drawEmote();
  }
}

void LegislatorActor::drawDetectionRing() {
  float rate = 0.18;
  int rings = 1 + scan_clock / rate;

  float master_alpha = 1.0 - Clamp((-0.80 + scan_clock) / 0.20, 0.0, 1.0);

  for (int x = 0; x < rings; x++) {
    float offset = rate * x;
    float percentage = Clamp((-offset + scan_clock) / 0.50, 0.0, 1.0);

    float radius = range * percentage;

    percentage = Clamp((-0.70 + percentage) / 0.30, 0.0, 1.0);
    float alpha = 1.0 - percentage;

    Color color = Game::palette[33];
    color.a = 255 * alpha * master_alpha;

    DrawCircleLinesV(position, radius, color);
  }
}

void LegislatorActor::drawDebug() {
  if (scanning) {
    DrawCircleLinesV(position, range, ORANGE);
  }

  EnemyActor::drawDebug();
}
