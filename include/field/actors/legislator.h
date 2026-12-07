#pragma once
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "data/animation.h"
#include "field/actors/player.h"
#include "system/sprite_atlas.h"


class LegislatorActor : public EnemyActor {
public:
  LegislatorActor(LegisActorData &data);
  ~LegislatorActor();

  void update() override;
  void raisingAnimation();
  void collisionDetection();

  void startScan();

  void scanningLogic();
  void detectedPlayer();

  void alertedLogic();
  void endTimer();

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
  bool alerted_end = false;

  Animation anim_raise = {{0, 1, 2}, 0.0};
  Animation anim_flashstep = {{3, 4, 5, 6, 7, 8, 9, 10}, 0.05};

  PlayerActor *plr = NULL;
  float awaiting_deletion = false;
};
