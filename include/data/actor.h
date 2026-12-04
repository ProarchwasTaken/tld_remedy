#pragma once
#include <raylib.h>
#include <vector>
#include "data/entity.h"
#include "enums.h"


struct ActorData : EntityData {
  ActorType actor_type;
  Vector2 position;
  Direction direction;
};


struct ServantActorData : ActorData {
  int object_id;
  std::vector<Direction> routine;
  float speed;
  TroopID troop_id;
};

struct LegisActorData : ActorData {
  int object_id;
  float interval;
  float speed;
  float range;
  TroopID troop_id;
};
