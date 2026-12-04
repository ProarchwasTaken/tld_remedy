#include <cstring>
#include <nlohmann/json_fwd.hpp>
#include <nlohmann/json.hpp>
#include <cassert>
#include <cctype>
#include <memory>
#include <raylib.h>
#include <string>
#include <fstream>
#include <vector>
#include <map>
#include <cstddef>
#include <plog/Log.h>
#include "enums.h"
#include "data/session.h"
#include "data/actor.h"
#include "data/entity.h"
#include "data/line.h"
#include "field/system/field_map.h"

using std::string, std::ifstream, nlohmann::json, std::vector, 
nlohmann::basic_json, std::make_unique;


vector<Line> FieldMap::collision_lines;

FieldMap::~FieldMap() {
  UnloadTexture(base);
  collision_lines.clear();

  for (auto &data : entity_queue) {
    data.reset();
  }
  entity_queue.clear();
}

void FieldMap::loadMap(Session *session, string map_name, 
                       string *spawn_name) 
{
  float start_time = GetTime();
  PLOGI << "Loading external map: '" << map_name << "'";

  string json_path = "data/maps/" + map_name + ".tmj";
  PLOGD << "Map Data Path: '" << json_path << "'";

  if (!FileExists(json_path.c_str())) {
    PLOGE << "'" << map_name + ".tmj" << "' not found!";
    throw;
  }

  base_path = "graphics/maps/" + map_name + ".png";
  overlay_path = "graphics/maps/" + map_name + "o.png";

  parseMapData(session, map_name, json_path, spawn_name);
  float elapsed_time = GetTime() - start_time;

  PLOGI << "Map Data for: '" << map_name << "' has been retrieved."; 
  PLOGD << "Retrieval Time: " << elapsed_time << "s";
}

void FieldMap::loadMapGraphics() {
  UnloadTexture(base);
  PLOGD << "Base Texture Path: '" << base_path << "'";
  assert(FileExists(base_path.c_str()));
  base = LoadTexture(base_path.c_str());

  UnloadTexture(overlay);
  assert(FileExists(overlay_path.c_str()));
  overlay = LoadTexture(overlay_path.c_str());
}

void FieldMap::parseMapData(Session *session, string &map_name, 
                            string json_path, string *spawn_name) 
{
  ifstream file(json_path);
  PLOGI << "Parsing map data...";
  json map_data = json::parse(file);

  for (basic_json layer : map_data["layers"]) {
    string layer_name = layer["name"];

    if (layer_name == "Collisions") {
      setupCollision(layer["objects"]);
    }
    else if (layer_name == "Spawnpoints") {
      if (spawn_name == NULL) findSpawnpoints(layer["objects"]);
      else findSpawnpoints(layer["objects"], *spawn_name);
    }
    else if (layer_name == "MapTransitions") {
      findMapTransitions(layer["objects"]);
    }
    else if (layer_name == "Pickups") {
      findPickups(session, map_name, layer["objects"]);
    }
    else if (layer_name == "Enemies") {
      findEnemies(session, map_name, layer["objects"]);
    }
    else if (layer_name == "Savepoints") {
      findSavePoints(layer["objects"]);
    }
  }

  if (map_data.find("properties") != map_data.end()) {
    for (basic_json property : map_data["properties"]) {
      string property_name = property["name"];
      if (property_name == "location") {
        string location = property["value"];

        PLOGI << "Detected location: " << location;
        std::strcpy(session->location, location.c_str());
      }
    }
  }

  file.close();
}

void FieldMap::setupCollision(json &layer_objects) {
  PLOGI << "Setting up the map's collision...";
  collision_lines.clear();

  for (basic_json object : layer_objects) {
    int object_id = object["id"];
    PLOGD << "Object ID:" << object_id;

    float base_x = object["x"];
    float base_y = object["y"];

    vector<Vector2> vertices;
    PLOGD << "Retrieving line vertices...";

    for (basic_json line : object["polyline"]) {
      float x = line["x"];
      float y = line["y"];

      Vector2 vertex = {base_x + x, base_y + y};
      vertices.push_back(vertex);
    }

    int count = vertices.size();
    PLOGD << "Constructing lines | Vertex Count: " << count;
    if (count <= 1) {
      PLOGE << "Vertex count is too low!";
      continue;
    }

    for (int index = 0; index < (count - 1); index++) {
      int next_index = index + 1;
      Vector2 start = vertices[index];
      Vector2 end = vertices[next_index];

      Line line = {start, end};
      collision_lines.push_back(line);
    }
  }

  PLOGI << "Finished. Lines created: " << collision_lines.size();
}

void FieldMap::findSpawnpoints(json &layer_objects) {
  PLOGI << "Searching for initial spawn points.";

  bool found_initial_plr = false;
  bool found_initial_com = false;
  for (basic_json object : layer_objects) {
    string type = object["type"];
    if (type != "initial") {
      continue;
    }

    float x = object["x"];
    float y = object["y"];
    Direction direction = Direction::DOWN;
    ActorType actor_type = ActorType::PLAYER;

    for (basic_json property : object["properties"]) {
      string property_name = property["name"];
      if (property_name == "direction") {
        direction = property["value"];
      }
      else if (property_name == "actor_type") {
        actor_type = property["value"];
      }
    }

    switch (actor_type) {
      case ActorType::PLAYER: {
        PLOGD << "Found initial spawn point for the player.";
        found_initial_plr = true;
        break;
      }
      case ActorType::COMPANION: {
        PLOGD << "Found initial spawn point for the companion actor.";
        found_initial_com = true;
        break;
      }
      default: {

      }
    }

    PLOGD << "(X: " << x << ", Y: " << y << ")";
    ActorData actor_data = {ACTOR, actor_type, {x, y}, direction};
    entity_queue.push_back(make_unique<ActorData>(actor_data));

    if (found_initial_plr && found_initial_com) {
      break;
    }
  }

  assert(found_initial_plr);
  assert(found_initial_com);
}

void FieldMap::findSpawnpoints(json &layer_objects, string spawn_name) {
  PLOGI << "Searching for transition spawn points with the same class" <<
    " as: '" << spawn_name << "'";

  bool found_transition = false;
  for (basic_json object : layer_objects) {
    float x = object["x"];
    float y = object["y"];

    Direction direction = Direction::DOWN;

    if (object.find("type") == object.end()) {
      continue;
    }

    for (basic_json property : object["properties"]) {
      string property_name = property["name"];

      if (property_name == "direction") {
        direction = property["value"];
      }
    }

    string type_value = object["type"];
    if (type_value == spawn_name) {
      PLOGD << "Found transition spawn point for the player.";
      PLOGD << "(X: " << x << ", Y: " << y << ")";
      ActorData plr_data = {ACTOR, ActorType::PLAYER, {x, y}, direction};
      entity_queue.push_back(make_unique<ActorData>(plr_data));

      ActorData com_data = {ACTOR, ActorType::COMPANION, {x, y}, 
        direction};
      entity_queue.push_back(make_unique<ActorData>(com_data));

      found_transition = true;
      break;
    }
  }

  if (!found_transition) {
    PLOGE << "Failed to find transition spawn points!";
    PLOGD << "Resorting to search for initial spawnpoints.";
    findSpawnpoints(layer_objects);
  }
}

void FieldMap::findMapTransitions(json &layer_objects) {
  PLOGI << "Searching for map transition triggers...";
  for (basic_json object : layer_objects) { 
    float x = object["x"];
    float y = object["y"];
    float width = object["width"];
    float height = object["height"];

    Rectangle rect = {x, y, width, height};
    if (object.find("properties") == object.end()) {
      continue;
    }

    string map_dest;
    string spawn_dest;
    Direction direction;

    FlagID flag = FlagID::NONE;
    bool require_flag = false;

    for (basic_json property : object["properties"]) {
      string property_name = property["name"];
      if (property_name == "map_dest") {
        map_dest = property["value"];
      }
      else if (property_name == "spawn_dest") {
        spawn_dest = property["value"];
      }
      else if (property_name == "direction") {
        direction = static_cast<Direction>(property["value"]);
      }
      else if (property_name == "require_flag") {
        require_flag = property["value"];
      }
      else if (property_name == "flag") {
        int id = property["value"];
        flag = static_cast<FlagID>(id);
      }
    }

    if (!require_flag) {
      flag = FlagID::NONE;
    }

    MapTransData data = {MAP_TRANSITION, map_dest, spawn_dest, rect, 
      direction, flag};
    PLOGD << "Trigger Data: {Map Destination: '" << map_dest <<
      "', Spawnpoint: '" << spawn_dest << "', Direction: " << direction
    << ", Flag Required: " << static_cast<int>(flag) << "}";
    entity_queue.push_back(make_unique<MapTransData>(data));
  }
}

void FieldMap::findPickups(Session *session, string &map_name, 
                           json &layer_objects) {
  PLOGI << "Searching for Pickup data...";
  for (basic_json object : layer_objects) {
    int object_id = object["id"];
    PLOGD << "Object ID: " << object_id;

    int active = activeObject(map_name, object_id, session->common,
                              session->common_count);
    if (active == 0) {
      PLOGD << "Object [ID: " << object_id << "] is marked as inactive.";
      continue;
    }

    float x = object["x"];
    float y = object["y"];
    Vector2 position = {x, y};

    string pickup_class = object["type"];
    for (char &letter : pickup_class) {
      letter = std::toupper(letter);
    }

    // Thank goodness that past me has already thought of this.
    std::map<string, PickupType> type_table = {
      {"SUPPLIES", PickupType::SUPPLIES},
      {"ITEM", PickupType::ITEM},
      {"FLAG", PickupType::FLAG}
    };

    auto result = type_table.find(pickup_class);
    if (result == type_table.end()) {
      PLOGE << "Pickup Class: '" << pickup_class << 
        "' does not match with any key on the table!";
      continue;
    }

    PickupType pickup_type = result->second;
    int count = 0;
    for (basic_json property : object["properties"]) {
      string property_name = property["name"];
      if (property_name == "count") {
        count = property["value"];
      }
    }

    if (count == 0 && pickup_type == PickupType::SUPPLIES) {
      continue;
    }

    PickupData data = {PICKUP, object_id, position, pickup_type, count};
    PLOGD << "Pickup Data: {Type: " << pickup_class << ", Count: " <<
    count << "}";

    entity_queue.push_back(make_unique<PickupData>(data));

    if (active == 2) {
      setupCommonData(map_name, object_id, session->common, 
                      &session->common_count, session->common_limit);
    }
  }
}

void FieldMap::findEnemies(Session *session, string &map_name,
                           json &layer_objects) {
  PLOGI << "Searching for enemy data";

  for (basic_json object : layer_objects) {
    int object_id = object["id"];
    PLOGD << "Object ID: " << object_id;

    int active = activeObject(map_name, object_id, session->enemy, 
                              session->enemy_count);
    if (active == 0) {
      PLOGD << "Enemy Object [ID: " << object_id << "] is marked as " <<
        "dead.";
      continue;
    } 

    string enemy_class = object["type"];
    if (enemy_class == "Servant") {
      parseServantProperties(object_id, object);
    }
    else if (enemy_class == "Legislator") {
      parseLegisProperties(object_id, object);
    }
    else {
      PLOGE << "'" << enemy_class << "' is not a valid enemy class!";
      continue;
    }

    if (active == 2) {
      setupCommonData(map_name, object_id, session->enemy, 
                      &session->enemy_count, session->enemy_limit);
    }
  }
}

void FieldMap::parseServantProperties(int object_id, json &servant) {
  float x = servant["x"];
  float y = servant["y"];
  Vector2 position = {x, y};

  vector<Direction> routine;
  float speed;
  TroopID troop;

  for (basic_json property : servant["properties"]) {
    string property_name = property["name"];
    if (property_name == "routine") {
      string raw_routine = property["value"];
      routine = parseServantRoutine(raw_routine);
    }
    else if (property_name == "speed") {
      speed = property["value"];
    }
    else if (property_name == "troop_id") {
      int id = property["value"];
      troop = static_cast<TroopID>(id);
    }
  }

  assert(!routine.empty());

  PLOGD << "{X: " << x << ", Y: " << y << "}";
  ServantActorData data = {ACTOR, ActorType::SERVANT, position, DOWN, 
    object_id, routine, speed, troop};

  entity_queue.push_back(make_unique<ServantActorData>(data));
}

vector<Direction> FieldMap::parseServantRoutine(string &raw_routine) {
  PLOGD << "Attempting to parse enemy direction routine: '" << 
  raw_routine << "'";
  vector<Direction> routine;
  string buffer;

  for (char letter : raw_routine) {
    if (letter == '-' || std::isdigit(letter)) {
      buffer.push_back(letter);
    }
    else if (letter == ',') {
      int num = std::stoi(buffer);
      PLOGD << "Direction number: " << num;
      buffer.clear();

      routine.push_back(static_cast<Direction>(num));
    }
  }

  if (!buffer.empty()) {
    PLOGW << "Buffer is not empty, this may cause problems!";
  }

  return routine;
}

void FieldMap::parseLegisProperties(int object_id, json &legislator) {
  float x = legislator["x"];
  float y = legislator["y"];
  Vector2 position = {x, y};

  float interval;
  float speed;
  float range;
  TroopID troop;

  for (basic_json property : legislator["properties"]) {
    string property_name = property["name"];
    if (property_name == "interval") {
      interval = property["value"];
    }
    else if (property_name == "speed") {
      speed = property["value"];
    }
    else if (property_name == "range") {
      range = property["value"];
    }
    else if (property_name == "troop_id") {
      int id = property["value"];
      troop = static_cast<TroopID>(id);
    }
  }

  PLOGD << "{X: " << x << ", Y: " << y << "}";
  LegisActorData data = {ACTOR, ActorType::LEGISLATOR, position, RIGHT,
    object_id, interval, speed, range, troop};

  entity_queue.push_back(make_unique<LegisActorData>(data));
}

void FieldMap::findSavePoints(json &layer_objects) {
  PLOGI << "Searching for Savepoint data.";
  for (basic_json object : layer_objects) {
    float x = object["x"];
    float y = object["y"];
    Vector2 position = {x, y};

    string type = object["type"];
    bool rest_point = type == "rest";

    SavePointData data = {SAVE_POINT, position, rest_point};
    PLOGD << "Savepoint data: {X: " << x << ", Y: " << y << "}";
    entity_queue.push_back(make_unique<SavePointData>(data));
  }
}

int FieldMap::activeObject(std::string map_name, int object_id, 
                            CommonData *begin, int count) 
{
  for (int x = 0; x < count; x++) {
    CommonData *data = begin + x;

    if (map_name != data->map_name) {
      continue;
    }

    PLOGD << object_id << "|" << data->object_id;
    if (object_id == data->object_id) {
      PLOGD << "Found existing common data for Object [ID: " << object_id
        << "]";
      return data->active;
    }
  }

  PLOGD << "There isn't any common data created for Object [ID:" <<
    object_id << "] yet.";
  return 2;
}

void FieldMap::setupCommonData(string map_name, int object_id,
                               CommonData *begin, int *count, int limit)
{
  assert(*count < limit);
  CommonData *data = begin + *count;
  data->object_id = object_id;
  data->active = true;
  std::strcpy(data->map_name, map_name.c_str());

  PLOGD << "Created Common Data. {Object ID: " << data->object_id << 
    ", Map Name: " << data->map_name << "}";
  *count += 1;
}

void FieldMap::drawMap() {
  DrawTexture(base, 0, 0, WHITE);
}

void FieldMap::drawOverlay() {
  DrawTexture(overlay, 0, 0, WHITE);
}

void FieldMap::drawCollLines() {
  for (Line line : collision_lines) {
    DrawCircleV(line.start, 2, ORANGE);
    DrawLineV(line.start, line.end, ORANGE);
  }
}
