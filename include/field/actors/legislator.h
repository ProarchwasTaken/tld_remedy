#pragma once
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "system/sprite_atlas.h"


class LegislatorActor : public EnemyActor {
public:
  LegislatorActor(LegisActorData &data);
  ~LegislatorActor();

  void update() override;

  void draw() override;

  static SpriteAtlas atlas;
private:
  float speed;
  float interval;
};
