#pragma once
#include <raylib.h>
#include "base/entity.h"


class FieldCamera : public Camera2D {
public:
  FieldCamera();

  void updateArea();
  void follow(Entity *entity);

  static Rectangle screen_area;
};
