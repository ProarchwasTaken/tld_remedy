#include <cassert>
#include <cstddef>
#include <raylib.h>
#include <raymath.h>
#include "enums.h"
#include "game.h"
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "data/field_event.h"
#include "utils/animation.h"
#include "system/sprite_atlas.h"
#include "scenes/field.h"
#include "field/system/camera.h"
#include "field/system/field_handler.h"
#include "field/actors/player.h"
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
  if (awaiting_deletion) {
    FieldHandler::raise<DeleteEntityEvent>(FieldEVT::DELETE_ENTITY, 
                                           this->entity_id);
    FieldHandler::raise<MarkAsDeadEvent>(FieldEVT::MARK_AS_DEAD,
                                         object_id);
    plr->setControllable(true);
    return;
  }

  if (alerted) {
    alertedLogic();
  }
  else if (scanning) {
    scanningLogic();
  }
  else {
    raisingAnimation();
    collisionDetection();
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

void LegislatorActor::collisionDetection() {
  if (plr == NULL) {
    Actor *ptr = Actor::getActor(ActorType::PLAYER);
    plr = static_cast<PlayerActor*>(ptr);
  }

  if (CheckCollisionRecs(collis_box.rect, plr->collis_box.rect)) {
    PLOGI << "Player has collided with enemy.";
    FieldHandler::raise<InitCombatEvent>(FieldEVT::INIT_COMBAT, troop);
    awaiting_deletion = true;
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

  if (plr == NULL) {
    Actor *ptr = Actor::getActor(ActorType::PLAYER);
    plr = static_cast<PlayerActor*>(ptr);
  }

  float distance = Vector2Distance(position, plr->position);
  float threshold = range * scan_clock;
  if (pursuing_enemy == -1 && plr->has_moved && distance <= threshold) {
    detectedPlayer();
  }

  if (scan_clock >= 1.0) {
    scanning = false;
    scan_clock = 0.0;
  }
}

void LegislatorActor::detectedPlayer() {
  assert(plr != NULL);

  PLOGI << "Player has been detected by LegislatorActor [ID: " <<
    this->entity_id << "]";
  scanning = false;
  alerted = true;
  pursuing_enemy = entity_id;

  emote = &emotes.sprites[0];
  animation = &anim_flashstep;
  sprite = &atlas.sprites[*animation->current];

  float difference = plr->position.x - position.x;
  if (difference < 0) {
    direction = LEFT;
  }
  else {
    direction = RIGHT;
  }

  plr->setControllable(false);

  FieldScene::sfx.play("enemy_alert");
  Game::bgm->fade(0.0, 1.0);
  Game::sleep(1.0);
}

void LegislatorActor::alertedLogic() {
  assert(plr != NULL);
  if (alerted_end) {
    FieldHandler::raise<InitCombatEvent>(FieldEVT::INIT_COMBAT, troop);
    plr->direction = UP;
    awaiting_deletion = true;
    return;
  }

  if (emote != NULL) {
    emote = NULL;
  }

  bool progressed = SpriteAnimation::play(animation, &anim_flashstep, 
                                          false);
  sprite = &atlas.sprites[*animation->current];

  if (progressed && *animation->current == 7) {
    position = plr->position;
    position.y -= 10;
    rectExCorrection(collis_box, bounding_box);
    FieldScene::sfx.play("enemy_alert_fs");
    return;
  }

  if (progressed && animation->current + 1 == animation->frames.end()) {
    PLOGI << "Preparing to initialize combat.";
    alerted_end = true;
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
    DrawCircleLinesV(position, range * scan_clock, YELLOW);
  }

  EnemyActor::drawDebug();
}
