#pragma once
#include <raylib.h>
#include <vector>
#include "enums.h"
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "data/rect_ex.h"
#include "field/actors/player.h"
#include "system/sprite_atlas.h"


class ServantActor : public EnemyActor {
public:
  ServantActor(ServantActorData &data);
  ~ServantActor();
  void correctSightRect();
  
  void update() override;
  void normalLogic();
  bool sightCheck();

  void pursue();

  void directionRoutine();
  Rectangle *getIdleSprite();

  void draw() override;
  void drawDebug() override;

  static SpriteAtlas atlas;
private:
  std::vector<Direction> routine;
  std::vector<Direction>::iterator current_direction;
  float routine_clock = 0.0;

  float turn_speed;

  RectEx sight;
  float sight_range = 96;
  bool pursuing = false;

  PlayerActor *plr = NULL;
  float awaiting_deletion = false;
};
