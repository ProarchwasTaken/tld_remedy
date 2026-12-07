#pragma once
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "data/animation.h"
#include "system/sprite_atlas.h"


class LegislatorActor : public EnemyActor {
public:
  LegislatorActor(LegisActorData &data);
  ~LegislatorActor();

  void update() override;
  void raisingAnimation();
  void startScan();

  void scanningLogic();

  void draw() override;
  void drawDetectionRing();

  void drawDebug() override;

  static SpriteAtlas atlas;
private:
  float speed;
  float interval;
  float range;

  float interval_clock = 0.0;

  float scan_time = 2.0;
  float scan_clock = 0.0;

  bool scanning = false;
  bool alerted = false;
  Animation anim_raise = {{0, 1, 2}, 0.0};
};
