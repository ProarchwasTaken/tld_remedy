#pragma once
#include <raylib.h>
#include <string>
#include "enums.h"
#include "base/actor.h"

class EnemyActor : public Actor {
public:
  EnemyActor(std::string name, ActorType enemy_type, Vector2 position,
             Direction direction, int object_id, TroopID troop);
  ~EnemyActor();

  static int pursuing_enemy;
protected:
  int object_id;
  TroopID troop;
};

