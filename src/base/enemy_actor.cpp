#include <raylib.h>
#include <string>
#include "enums.h"
#include "base/actor.h"
#include "base/enemy_actor.h"

int EnemyActor::pursuing_enemy = -1;


EnemyActor::EnemyActor(std::string name, ActorType enemy_type, 
                       Vector2 position, Direction direction, 
                       int object_id, TroopID troop) : 
  Actor(name, enemy_type, position, direction) 
{
  this->object_id = object_id;
  this->troop = troop;
}

EnemyActor::~EnemyActor() {
  if (pursuing_enemy == entity_id) {
    pursuing_enemy = -1;
  }
}
