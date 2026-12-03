#include <cassert>
#include <raylib.h>
#include "enums.h"
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "system/sprite_atlas.h"
#include "field/actors/legislator.h"

SpriteAtlas LegislatorActor::atlas("actors", "legislator_actor");


LegislatorActor::LegislatorActor(LegisActorData &data) : 
  EnemyActor("Legislator", ActorType::LEGISLATOR, data.position, RIGHT, 
             data.object_id, data.troop_id)
{
  speed = data.speed;
  interval = data.interval;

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

}

void LegislatorActor::draw() {
  assert(sprite != NULL);
  assert(direction != DOWN || direction != UP);

  Rectangle source = *sprite;
  source.width = source.width * direction;
  DrawTexturePro(atlas.sheet, source, bounding_box.rect, {0, 0}, 0, 
                 WHITE);

  if (emote != NULL) {
    drawEmote();
  }
}

