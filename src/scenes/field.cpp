#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <thread>
#include <raylib.h>
#include <plog/Log.h>
#include "enums.h"
#include "game.h"
#include "base/entity.h"
#include "base/actor.h"
#include "base/enemy_actor.h"
#include "data/actor.h"
#include "data/entity.h"
#include "data/field_event.h"
#include "data/actor_event.h"
#include "data/session.h"
#include "system/sound_atlas.h"
#include "utils/text.h"
#include "utils/flag.h"
#include "menu/panels/dialog.h"
#include "menu/panels/file_select.h"
#include "field/system/field_map.h"
#include "field/system/field_handler.h"
#include "field/system/actor_handler.h"
#include "field/actors/player.h"
#include "field/actors/companion.h"
#include "field/actors/servant.h"
#include "field/actors/legislator.h"
#include "field/entities/map_trans.h"
#include "field/entities/pickup.h"
#include "field/entities/save_point.h"
#include "field/sequences/rest.h"
#include "field/sequences/reject.h"
#include "field/sequences/incap.h"
#include "field/sequences/ds_erwin_mild.h"
#include "field/sequences/ds_erwin_severe.h"
#include "scenes/field.h"
#ifndef NDEBUG
#include "field/system/field_commands.h"
#include "field/sequences/db_01.h"
#include "field/sequences/db_02.h"
#endif // !NDEBUG

using std::unique_ptr, std::make_unique, std::string, std::vector;
bool fieldAlgorithm(unique_ptr<Entity> &e1, unique_ptr<Entity> &e2);

SoundAtlas FieldScene::sfx("field");


FieldScene::FieldScene(GameMode mode, SubWeaponID sub_weapon, 
                       CompanionID companion) 
{
  PLOGI << "Starting a new session.";
  session = make_unique<Session>();
  session->version = Game::session_version;
  session->game_mode = mode;

  initPlayerData(sub_weapon);
  initCompanionData(companion);

  setup("rem_01");
}

FieldScene::FieldScene(Session *session_data) {
  assert(session_data != NULL);

  PLOGI << "Loading existing session data.";
  session = make_unique<Session>();
  *session = *session_data;
  setup(session->map_name);  
}

FieldScene::FieldScene(string map_name, SubWeaponID weapon, 
                       CompanionID companion) 
{
  PLOGI << "Initializing the field scene with the map: " << map_name;
  session = make_unique<Session>();
  session->version = Game::session_version;

  initPlayerData(weapon);
  initCompanionData(companion);

  session->player.life = session->player.max_life;
  session->flags[3].raised = true;

  setup(map_name);
}

FieldScene::~FieldScene() {
  if (sequence != nullptr) {
    sequence.reset();
  }

  Entity::clear(entities);
  assert(Actor::existing_actors.empty());

  UnloadTexture(vignette);
  field.reset();
  session.reset();

  Actor::emotes.release();
  assert(Actor::emotes.users() == 0);

  PlayerActor::atlas.release();
  assert(PlayerActor::atlas.users() == 0);

  CompanionActor::atlas.release();
  assert(CompanionActor::atlas.users() == 0);

  ServantActor::atlas.release();
  assert(ServantActor::atlas.users() == 0);

  Pickup::atlas.release();
  assert(Pickup::atlas.users() == 0);

  SavePoint::atlas.release();
  assert(SavePoint::atlas.users() == 0);
  sfx.release();

  if (panel != nullptr) {
    panel.reset();
  }
  PLOGI << "Unloaded the Field scene.";
}

void FieldScene::initPlayerData(SubWeaponID weapon_id) {
  PLOGI << "initializing Player data...";
  Player *player = &session->player;

  std::strcpy(player->name, "Mary");
  player->member_id = PartyMemberID::MARY;
  player->weapon_id = weapon_id;

  player->life = 7;
  player->max_life = 15;

  player->init_morale = 10;
  player->max_morale = 15;

  player->offense = 4;
  player->defense = 4;
  player->intimid = 4;
  player->persist = 4;
  player->dexterity = 4;
  player->discipline = 4;

  player->recovery = 1.0;
  player->resilience = 0.5;

  switch (weapon_id) {
    case SubWeaponID::KNIFE: {
      PLOGI << "Applying Knife status changes.";
      player->dexterity += 2;
      player->intimid += 2;
      break;
    }
    case SubWeaponID::BAT: {
      PLOGI << "Applying Bat status changes.";
      player->init_morale = 5;
      player->max_morale -= 5;

      player->offense += 5;
      player->intimid += 2;
      player->discipline -= 2;

      player->recovery -= 0.15;
      break;
    }
    default: {
      PLOGE << "Invalid SubWeapon ID!";
      throw;
    }
  }
}

void FieldScene::initCompanionData(CompanionID companion_id) {
  PLOGI << "Initializing Companion data...";
  Companion *companion = &session->companion;

  switch (companion_id) {
    case CompanionID::ERWIN: {
      std::strcpy(companion->name, "Erwin");
      companion->member_id = PartyMemberID::ERWIN;
      companion->companion_id = companion_id;

      companion->life = 20;
      companion->max_life = 20;

      companion->init_morale = 10;
      companion->max_morale = 15;

      companion->offense = 4;
      companion->defense = 4;
      companion->intimid = 6;
      companion->persist = 6;
      companion->dexterity = 5;
      companion->discipline = 5;

      companion->recovery = 1.0;
      companion->resilience = 0.5;
      break;
    }
    case CompanionID::XANDER: {
      std::strcpy(companion->name, "Xander");
      companion->member_id = PartyMemberID::XANDER;
      companion->companion_id = companion_id;

      companion->life = 30;
      companion->max_life = 30;

      companion->init_morale = 0;
      companion->max_morale = 0;

      companion->offense = 12;
      companion->defense = 8;
      companion->intimid = 4;
      companion->persist = 3;
      companion->dexterity = 4;
      companion->discipline = 1;

      companion->recovery = 0.35;
      companion->resilience = 0.75;
      break;
    }
    default: {
      PLOGE << "Invalid Companion ID!";
      throw;
    }
  }

  PLOGI << "Initialized data for: " << companion->name;
}

void FieldScene::setup(string starting_map) {
  PLOGI << "Setting up the field scene...";
  scene_id = SceneID::FIELD;

  field = make_unique<FieldMap>();
  loadMapProcedure(starting_map, NULL, false);

  PlayerActor::setControllable(true);
  CompanionActor::setAtlas(session->companion.companion_id);

  Actor::emotes.use();
  PlayerActor::atlas.use();
  CompanionActor::atlas.use();
  ServantActor::atlas.use();
  Pickup::atlas.use();
  SavePoint::atlas.use();

  #ifndef NDEBUG
  static CommandSystem command_system;
  command_system.assignScene(this);
  #endif // !NDEBUG
  
  sfx.use();
  vignette = LoadTexture("graphics/overlays/field_vignette.png");

  Game::bgm->prepare("field");
  Game::bgm->play();
  PLOGI << "Field scene is ready to go!";
}

void FieldScene::onSceneReturn(SceneID from) {
  assert(from != scene_id);
  PLOGD << "Running functions for when the game returns to this scene.";
  float multiplier = getPartySpeed();
  updatePartySpeed(multiplier);

  updateInjury(session->player);
  updateInjury(session->companion);

  if (Flag::check(session.get(), FlagID::DEATH_SAVE)) {
    assert(from == SceneID::COMBAT);
    deathsaveProcedure();
  }
}

void FieldScene::deathsaveProcedure() {
  PLOGI << "Running death save procedure.";

  string current_map = session->map_name;
  PLOGD << "Current Map: '" << current_map << "'";
  string previous_map = session->prev_map1;
  PLOGD << "Previous Map: '" << previous_map << "'";
  string oldest_map = session->prev_map2;
  PLOGD << "Oldest Map: '" << oldest_map << "'";

  string next_map;
  if (!oldest_map.empty() && oldest_map != current_map) {
    next_map = oldest_map;
  }
  else if (!previous_map.empty()){
    next_map = previous_map;
  }
  else {
    next_map = current_map;
    assert(!next_map.empty());
  }

  PLOGI << "Map Selected: '" << next_map << "'";
  loadMapProcedure(next_map, NULL, false);
  clearMapHistory();

  Flag::set(session.get(), FlagID::DEATH_SAVE, false);
  initSequence(SequenceID::INCAP);
}

float FieldScene::getPartySpeed() {
  float speed_penalty = 0;

  for (int x = 0; x < STATUS_LIMIT; x++) {
    StatusID p_effect = session->player.status[x];
    StatusID c_effect = session->companion.status[x];

    if (p_effect == StatusID::CRIPPLED_LEG) {
      speed_penalty += 0.10;
    }

    if (c_effect == StatusID::CRIPPLED_LEG) {
      speed_penalty += 0.10;
    }
  }

  PLOGD << "Speed Penalty: -%" << speed_penalty * 100;
  float party_speed = 1.0 - speed_penalty;
  return party_speed;
}

void FieldScene::updatePartySpeed(float multiplier) {
  assert(player_actor != NULL);
  assert(companion_actor != NULL);
  PLOGI << "Party Speed: " << multiplier;

  float default_speed = player_actor->default_speed;
  player_actor->movement_speed = default_speed * multiplier;

  default_speed = companion_actor->default_speed;
  companion_actor->movement_speed = default_speed * multiplier;
}

void FieldScene::updateInjury(Character &party_member) {
  float life = party_member.life;
  float max_life = party_member.max_life;

  int injury = 0;
  float percentage = life / max_life;

  if (percentage < 0.90) {
    injury += 1;
  }

  if (percentage < 0.60) {
    injury += 1;
  }

  if (percentage < 0.30) {
    injury += 2;
  }

  for (int x = 0; x < STATUS_LIMIT; x++) {
    StatusID effect = party_member.status[x];

    switch (effect) {
      case StatusID::BROKEN_ARM: {
        injury += 1;
        break;
      }
      case StatusID::CRIPPLED_LEG: {
        injury += 2;
        break;
      }
      case StatusID::MANGLED: {
        injury += 3;
        break;
      }
      default: {
        continue;
      }
    }
  }

  PLOGI << party_member.name << " Injury: " << injury;
  party_member.injury = injury;
}

void FieldScene::loadMapProcedure(string map_name, string *spawn_name,
                                  bool map_history) 
{
  PLOGI << "Beginning map load procedure";

  PLOGI << "Retrieving external map data on a separate thread.";
  map_loading = std::thread(&FieldMap::loadMap, field.get(), 
                            session.get(), map_name, spawn_name);

  if (map_history) {
    PLOGI << "Updating map history.";
    std::strcpy(session->prev_map2, session->prev_map1);
    std::strcpy(session->prev_map1, session->map_name);
  }

  std::strcpy(session->map_name, map_name.c_str());

  updateInjury(session->player);
  updateInjury(session->companion);
  session->party_speed = getPartySpeed();
}

void FieldScene::loadWrapup() {
  field->loadMapGraphics();
  ActorHandler::clearEvents();

  if (!entities.empty()) {
    Entity::clear(entities);
    player_actor = NULL;
    companion_actor = NULL;
  }

  setupEntities();
  updatePartySpeed(session->party_speed);

  camera.target = player_actor->position;
  camera.updateArea();

  PLOGI << "Showtime! The map is now loaded, and ready to go!";
  Game::fadein(0.25);
}

void FieldScene::clearMapHistory() {
  std::strcpy(session->prev_map1, "");
  std::strcpy(session->prev_map2, "");
  PLOGI << "Cleared map history.";
}

void FieldScene::setupEntities() {
  PLOGI << "Setting up field entities...";
  PLOGD << "Entities to be created: " << field->entity_queue.size();

  for (auto &data : field->entity_queue) {
    unique_ptr<Entity> entity;

    switch (data->type) {
      case EntityType::ACTOR: {
        setupActor(static_cast<ActorData*>(data.get()));
        break;
      }
      case EntityType::MAP_TRANSITION: {
        MapTransData *trans_data = static_cast<MapTransData*>(data.get());
        entity = make_unique<MapTransition>(session.get(), *trans_data);
        break;
      }
      case EntityType::PICKUP: {
        PickupData *pick_data = static_cast<PickupData*>(data.get());
        entity = make_unique<Pickup>(session.get(), *pick_data);
        break;
      }
      case EntityType::SAVE_POINT: {
        SavePointData *save_data = static_cast<SavePointData*>(
          data.get());
        entity = make_unique<SavePoint>(*save_data);
        break;
      }
      default: {

      }
    }

    if (entity != nullptr) {
      entities.push_back(std::move(entity));
    }

    data.reset();
  }

  field->entity_queue.clear();
}

void FieldScene::setupActor(ActorData *data) {
  unique_ptr<Entity> entity;
  Vector2 position = data->position;
  Direction direction = data->direction;

  switch (data->actor_type) {
    case ActorType::PLAYER: {
      entity = make_unique<PlayerActor>(position, direction);
      player_actor = static_cast<PlayerActor*>(entity.get());
      break;
    }
    case ActorType::COMPANION: {
      entity = make_unique<CompanionActor>(position, direction);
      companion_actor = static_cast<CompanionActor*>(entity.get());
      break;
    }
    case ActorType::SERVANT: {
      ServantActorData *enemy_data = static_cast<ServantActorData*>(data);
      entity = make_unique<ServantActor>(*enemy_data);
      break;
    }
    case ActorType::LEGISLATOR: {
      LegisActorData *enemy_data = static_cast<LegisActorData*>(data);
      entity = make_unique<LegislatorActor>(*enemy_data);
      break;
    }
  }

  if (entity != nullptr) {
    entities.push_back(std::move(entity));
  }
}

void FieldScene::update() { 
  if (map_loading.joinable()) {
    map_loading.join();
    loadWrapup();
  }

  #ifndef NDEBUG
  CommandSystem::process();
  #endif // !NDEBUG

  actorBehavior();

  if (Game::state() != GameState::SLEEP) {
    for (unique_ptr<Entity> &entity : entities) {
      entity->update();
    }

    camera.follow(player_actor);
    eventProcessing();
  }

  if (panel_mode) {
    panelLogic();
    return;
  }

  if (sequence != nullptr) {
    sequenceLogic();
  } 
}

void FieldScene::panelLogic() {
  assert(panel != nullptr);
  panel->update();

  if (panel->terminate) {
    panelTermination();
  }
}

void FieldScene::panelTermination() {
  assert(panel != nullptr);

  if (panel->id == PanelID::DIALOG) {
    dialogHandling();
  }
  else if (sequence == nullptr && panel->id == PanelID::FILE_SELECT) {
    PLOGD << "Detected that FileSelect was closed outside of a sequence.";
    PlayerActor::setControllable(true);
  }

  panel.reset();
  panel_mode = false;
}

void FieldScene::sequenceLogic() {
  assert(sequence != nullptr);
  sequence->update();

  if (sequence->end_sequence) {
    sequence.reset();
  }
}

void FieldScene::dialogHandling() {
  assert(panel != nullptr && panel->id == PanelID::DIALOG);

  DialogPanel *dialog = static_cast<DialogPanel*>(panel.get());
  if (dialog->selected != NULL && sequence != nullptr) {
    sequence->dialogHandling(*dialog->selected);
  }

  if (sequence == nullptr) {
    PLOGD << "Detected that dialog was closed outside of a sequence.";
    PlayerActor::setControllable(true);
  }
}

void FieldScene::actorBehavior() {
  for (auto &event : *actor_handler.get()) {
    eventEvaluation(event);
  }

  for (Actor *actor : Actor::existing_actors) {
    actor->behavior();
  }

  actor_handler.clearEvents();
}

void FieldScene::eventEvaluation(unique_ptr<ActorEvent> &event) {
  for (Actor *actor : Actor::existing_actors) {
    if (event == nullptr) {
      break;
    }

    actor->evaluateEvent(event);
  }
}

void FieldScene::eventProcessing() {
  EventPool<FieldEvent> *event_pool = evt_handler.get();
  if (!event_pool->empty()) {
    PLOGI << "Field Events raised: " << event_pool->size();
    for (auto &event : *event_pool) {
      eventHandling(event);
      event.reset();
    }

    evt_handler.clear();
  }

  actor_handler.transferEvents();

  if (init_load) {
    loadMapProcedure(next_map.map_name, &next_map.spawn_point);
    Game::fadeout(0.25);
    init_load = false;
  }
}

void FieldScene::eventHandling(unique_ptr<FieldEvent> &event) {
  switch (event->event_type) {
    case FieldEVT::LOAD_MAP: {
      PLOGD << "Event detected: LoadMapEvent";
      auto *event_data = static_cast<LoadMapEvent*>(event.get());

      string map_name = event_data->map_name;
      string *spawn_name = &event_data->spawn_point;

      PLOGI << "Preparing to load map: '" << map_name << "' at " <<
        "spawnpoint: '" << *spawn_name << "'";
      next_map = *event_data;
      init_load = true;
      break;
    }
    case FieldEVT::SAVE_SESSION: {
      PLOGD << "Event Detected: SaveSessionEvent";

      PLOGI << "Opening File Select in save mode.";
      panel = make_unique<FileSelectPanel>(session.get());
      panel_mode = true;

      if (sequence == nullptr) {
        PLOGD << "Detected that File Select was opened outside of a " 
          << "sequence.";
        PlayerActor::setControllable(false);
      }
      break;
    }
    case FieldEVT::OPEN_MENU: {
      PLOGD << "Event Detected: OpenMenuEvent";
      Game::openCampMenu(session.get());
      break;
    }
    case FieldEVT::OPEN_MENU_SC: {
      PLOGD << "Event Detected: OpenMenuSCEvent";
      auto *event_data = static_cast<OpenMenuSCEvent*>(event.get());
      Game::openCampMenu(session.get(), &event_data->shortcut);
      break;
    }
    case FieldEVT::OPEN_REST: {
      PLOGD << "Event Detected: OpenRestMenuEvent";
      Game::openRestMenu(session.get());
      break;
    }
    case FieldEVT::INIT_COMBAT: {
      PLOGD << "Event Detected: InitCombatEvent";
      auto *event_data = static_cast<InitCombatEvent*>(event.get());

      Game::initCombat(session.get(), event_data->id);
      sfx.play("combat_init");
      break;
    }
    case FieldEVT::INIT_COMBAT_FORCED: {
      PLOGD << "Event Detected: InitCombatFEvent";
      auto *event_data = static_cast<InitCombatFEvent*>(event.get());

      TroopID id = event_data->id;
      int reward = event_data->reward;

      Game::initCombat(session.get(), id, reward);
      sfx.play("combat_init");
      break;
    }
    case FieldEVT::GOTO_TITLE: {
      PLOGD << "Event Detected: GotoTitleEvent";
      Game::loadTitleScreen();
      break;
    }
    case FieldEVT::GAME_OVER: {
      PLOGD << "Event Detected: GameOverEvent";
      auto *event_data = static_cast<GameOverEvent*>(event.get());
      string reason = event_data->reason;

      Game::gameover(reason);
      break;
    }
    case FieldEVT::DELETE_ENTITY: {
      PLOGD << "Event detected: DeleteEntityEvent";
      auto *event_data = static_cast<DeleteEntityEvent*>(event.get());

      int entity_id = event_data->entity_id;

      PLOGI << "Attempting to delete Entity [ID: " << entity_id << "]";
      deleteEntity(entity_id);
      break;
    }
    case FieldEVT::UPDATE_COMMON_DATA: {
      PLOGD << "Event detected: UpdateCommonEvent";
      auto *event_data = static_cast<UpdateCommonEvent*>(event.get());

      int object_id = event_data->object_id;
      bool active = event_data->active;

      PLOGI << "Updating common data associated with Object ID: " 
        << object_id;
      updateCommonData(object_id, active);
      break;
    }
    case FieldEVT::MARK_AS_DEAD: {
      PLOGD << "Event detected: MarkAsDeadEvent";
      auto *event_data = static_cast<MarkAsDeadEvent*>(event.get());

      int object_id = event_data->object_id;

      PLOGI << "Marking enemy associated with Object ID: " << object_id <<
      " as dead.";
      markEnemyAsDead(object_id);
      break;
    }
    case FieldEVT::REVIVE_ENEMIES: {
      PLOGD << "Event detected: ReviveEnemiesEvent";
      reviveDeadEnemies();
      break;
    }
    case FieldEVT::CHANGE_SUPPLIES: {
      PLOGD << "Event detected: SetSuppliesEvent";
      auto *event_data = static_cast<SetSuppliesEvent*>(event.get());

      int value = event_data->value;

      PLOGI << "Changing value of 'supplies' to: " << value;
      session->supplies = value;
      break;
    }
    case FieldEVT::ADD_SUPPLIES: {
      PLOGD << "Event detected: AddSuppliesEvent";
      auto *event_data = static_cast<AddSuppliesEvent*>(event.get());

      int magnitude = event_data->magnitude;

      PLOGI << "Incrementing value of 'supplies' by: " << magnitude;
      session->supplies += magnitude;
      break;
    }
    case FieldEVT::CHANGE_PLR_LIFE: {
      PLOGD << "Event detected: SetPlrLifeEvent";
      auto *event_data = static_cast<SetLifeEvent*>(event.get());

      float value = event_data->value;

      PLOGI << "Changing the player's life expectancy to: " << value;
      session->player.life = value;
      break;
    }
    case FieldEVT::CHANGE_COM_LIFE: {
      PLOGD << "Event detected: SetComLifeEvent";
      auto *event_data = static_cast<SetLifeEvent*>(event.get());

      float value = event_data->value;

      PLOGI << "Changing the Companion's life Expectancy to: " << value;
      session->companion.life = value;
      break;
    }
    case FieldEVT::ADD_ITEM: {
      PLOGD << "Event detected: AddItemEvent";
      auto *event_data = static_cast<AddItemEvent*>(event.get());
      addItem(event_data->item);
      break;
    }
    case FieldEVT::REMOVE_ITEM: {
      PLOGD << "Event detected: RemoveItemEvent";
      auto *event_data = static_cast<RemoveItemEvent*>(event.get());
      removeItem(session.get(), event_data->item);
      break;
    }
    case FieldEVT::CLEAR_INV: {
      PLOGD << "Event detected: ClearInvEvent";
      clearInventory();
      break;
    }
    case FieldEVT::PLR_ADD_EFFECT:
    case FieldEVT::COM_ADD_EFFECT: {
      PLOGD << "Event detected: AddEffectEvent";
      auto *event_data = static_cast<AddEffectEvent*>(event.get());
      addStatusEffect(event_data->event_type, event_data->effect_id);
      break;
    }
    case FieldEVT::PLR_RM_EFFECT:
    case FieldEVT::COM_RM_EFFECT: {
      PLOGD << "Event detected: RemoveEffectEvent";
      auto *event_data = static_cast<RemoveEffectEvent*>(event.get());
      removeStatusEffect(event_data->event_type, event_data->effect_id);
      break;
    }
    case FieldEVT::OPEN_DIALOG: {
      PLOGD << "Event detected: OpenDialogEvent";
      auto *event_data = static_cast<OpenDialogEvent*>(event.get());
      openDialog(event_data);
      break;
    }
    case FieldEVT::OPEN_DIALOG_EX: {
      PLOGD << "Event detected: OpenDialogEventEx";
      auto *event_data = static_cast<OpenDialogEventEx*>(event.get());
      openDialogEx(event_data);
      break;
    }
    case FieldEVT::START_SEQUENCE: {
      PLOGD << "Event detected: StartSequenceEvent";
      auto *event_data = static_cast<StartSequenceEvent*>(event.get());
      SequenceID sequence_id = event_data->sequence;
      initSequence(sequence_id);
      break;
    }
    case FieldEVT::START_FLAG_SEQUENCE: {
      PLOGD << "Event detected: StartFSequenceEvent";
      auto *event_data = static_cast<StartFSequenceEvent*>(event.get());

      SequenceID sequence_id = event_data->sequence;
      FlagID flag = event_data->flag;

      initSequence(sequence_id, flag);
    }
  }
}

void FieldScene::initSequence(SequenceID sequence_id) {
  if (sequence != nullptr) {
    sequence.reset();
  }

  switch (sequence_id) { 
    #ifndef NDEBUG
    case SequenceID::DB_01: {
      sequence = make_unique<DBSequence01>();
      break;
    } 
    case SequenceID::DB_02: {
      sequence = make_unique<DBSequence02>();
      break;
    }
    #endif // !NDEBUG
    case SequenceID::REST: {
      sequence = make_unique<RestSequence>();
      break;
    }
    case SequenceID::INCAP: {
      sequence = make_unique<IncapSequence>(session.get());
      break;
    }
    case SequenceID::DS_ERWIN_MILD: {
      sequence = make_unique<DSErwinMild>();
      break;
    }
    case SequenceID::DS_ERWIN_SEVERE: {
      sequence = make_unique<DSErwinSevere>();
      break;
    }
    default: {
      PLOGE << "Sequence [ID: " << static_cast<int>(sequence_id) <<
      " is either invalid, or requires an Flag ID!";
    }
  }

  assert(sequence != nullptr);
}

void FieldScene::initSequence(SequenceID sequence_id, FlagID flag) {
  if (sequence != nullptr) {
    sequence.reset();
  }

  switch (sequence_id) {
    case SequenceID::REJECT: {
      sequence = make_unique<RejectSequence>(flag);
      break;
    }
    default: {
      PLOGE << "Sequence [ID: " << static_cast<int>(sequence_id) <<
      " is either invalid, or doesn't require an Flag ID!";
    }
  }

  assert(sequence != nullptr);
}

void FieldScene::openDialog(OpenDialogEvent *event) {
  Vector2 position = {97, 183};
  bool end_prompt = event->end_prompt;
  bool visible_frame = event->visible_frame;
  bool open_instant = event->open_instant;
  bool close_instant = event->close_instant;
  float auto_time = event->auto_time;

  panel = make_unique<DialogPanel>(position, event->dialog, end_prompt,
                                   visible_frame, open_instant,
                                   close_instant, auto_time);
  panel_mode = true;

  if (sequence == nullptr) {
    PLOGD << "Detected that dialog was opened outside of a sequence.";
    PlayerActor::setControllable(false);
  }
}

void FieldScene::openDialogEx(OpenDialogEventEx *event) {
  Vector2 position = {97, 170};

  string name = event->name;
  string title = event->title;
  bool end_prompt = event->end_prompt;
  bool visible_frame = event->visible_frame;
  bool open_instant = event->open_instant;
  bool close_instant = event->close_instant;
  float auto_time = event->auto_time;

  panel = make_unique<DialogPanel>(position, name, title, event->dialog, 
                                   end_prompt, visible_frame, 
                                   open_instant, close_instant, 
                                   auto_time);
  panel_mode = true;

  if (sequence == nullptr) {
    PLOGD << "Detected that dialog was opened outside of a sequence.";
    PlayerActor::setControllable(false);
  }
}

void FieldScene::addStatusEffect(FieldEVT type, StatusID effect_id) {
  Character *target;
  if (type == FieldEVT::PLR_ADD_EFFECT) {
    target = &session->player;
  }
  else if (type == FieldEVT::COM_ADD_EFFECT) {
    target = &session->companion;
  }
  else {
    PLOGE << "Invalid Event Type!";
    return;
  }

  PLOGD << "Target: '" << target->name << "'";
  if (target->status_count == target->status_limit) {
    PLOGI << "Target's status count is at it's limit!";
    return;
  }

  StatusID *empty_slot = NULL;
  for (int x = 0; x < target->status_limit; x++) {
    StatusID *status_slot = &target->status[x];

    if (*status_slot == effect_id) {
      PLOGE << "Target already has that status effect!";
      return;
    }

    if (empty_slot == NULL && *status_slot == StatusID::NONE) {
      PLOGD << "Found empty status slot.";
      empty_slot = status_slot;
    }
  }

  assert(empty_slot != NULL);
  PLOGI << "Afflicting target with status effect of ID: " << 
    static_cast<int>(effect_id); 
  *empty_slot = effect_id;

  target->status_count++;
  assert(target->status_count <= target->status_limit);
}

void FieldScene::removeStatusEffect(FieldEVT type, StatusID effect_id) {
  Character *target;
  if (type == FieldEVT::PLR_RM_EFFECT) {
    target = &session->player;
  }
  else if (type == FieldEVT::COM_RM_EFFECT) {
    target = &session->companion;
  }
  else {
    PLOGE << "Invalid Event Type!";
    return;
  }

  PLOGD << "Target: '" << target->name << "'";
  if (target->status_count == 0) {
    PLOGI << "Target doesn't have any status effects!";
    return;
  }

  for (int x = 0; x < target->status_limit; x++) {
    StatusID *status_slot = &target->status[x];

    if (*status_slot == effect_id) {
      PLOGI << "Cured target of status effect: " << 
        static_cast<int>(effect_id);

      *status_slot = StatusID::NONE;
      target->status_count--;
      assert(target->status_count >= 0);
      break;
    }
  }
}

void FieldScene::addItem(ItemID item) {
  assert(item != ItemID::NONE);
  int limit = session->item_limit;

  if (session->item_count == limit) {
    PLOGE << "Player's inventory is full!";
    return;
  }

  for (int index = 0; index < limit; index++) {
    ItemID *slot = &session->inventory[index];

    bool empty_slot = *slot == ItemID::NONE;
    if (empty_slot) {
      *slot = item;
      session->item_count++;
      PLOGI << "Added Item: " << static_cast<int>(*slot) <<
        " to player's inventory.";
      break;
    }
  }

  assert(session->item_count <= limit);
}

void FieldScene::removeItem(Session *session, ItemID item) {
  assert(item != ItemID::NONE);
  if (session->item_count == 0) {
    PLOGE << "Player's inventory is empty!";
    return;
  }

  int limit = session->item_limit;
  for (int index = 0; index < limit; index++) {
    ItemID *slot = &session->inventory[index];

    if (*slot == item) {
      PLOGI << "Removed Item: " << static_cast<int>(*slot) <<
        " from player's inventory.";
      *slot = ItemID::NONE;
      session->item_count--;
      break;
    }
  }

  assert(session->item_count >= 0);
}

void FieldScene::clearInventory() {
  int limit = session->item_limit;
  for (int index = 0; index < limit; index++) {
    ItemID *slot = &session->inventory[index];
    *slot = ItemID::NONE;
  }

  session->item_count = 0;
  PLOGI << "Cleared the player's inventory.";
}

void FieldScene::updateCommonData(int object_id, bool active) {
  int common_count = session->common_count;
  for (int x = 0; x < common_count; x++) {
    CommonData *data = &session->common[x];

    string map_name = data->map_name;

    if (map_name != session->map_name) {
      continue;
    }

    if (object_id == data->object_id) {
      data->active = active;
      return;
    }
  }

  PLOGE << "Failed to find common data!";
}

void FieldScene::markEnemyAsDead(int object_id) {
  int enemy_count = session->enemy_count;
  for (int x = 0; x < enemy_count; x++) {
    CommonData *data = &session->enemy[x];

    string map_name = data->map_name;

    if (map_name != session->map_name) {
      continue;
    }

    if (object_id == data->object_id) {
      data->active = false;
      return;
    }
  }

  PLOGE << "Failed to find enemy data associated with object id:" <<
  object_id;
}

void FieldScene::reviveDeadEnemies() {
  int enemy_count = session->enemy_count;
  for (int x = 0; x < enemy_count; x++) {
    CommonData *data = &session->enemy[x];

    if (!data->active) {
      data->active = true;
      PLOGD << "Object [ID:" << data->object_id << "] is now active.";
    }
  }
}

void FieldScene::deleteEntity(int entity_id) {
  vector<unique_ptr<Entity>> temporary;

  for (auto &entity : entities) {
    if (entity->entity_id == entity_id) {
      PLOGD << "Found Entity [ID: " << entity_id << "]";
      entity.reset();
    }
    else {
      unique_ptr<Entity> temp_entity = nullptr;
      entity.swap(temp_entity);

      temporary.push_back(std::move(temp_entity));
    }
  }

  entities.clear();
  temporary.swap(entities);
}

void FieldScene::draw() {
  std::sort(entities.begin(), entities.end(), fieldAlgorithm);

  BeginMode2D(camera); 
  {
    field->drawMap();

    for (unique_ptr<Entity> &entity : entities) {
      entity->draw();
    }

    field->drawOverlay();

    #ifndef NDEBUG
    if (Game::debugInfo()) {
      for (unique_ptr<Entity> &entity : entities) {
        entity->drawDebug();
      }

      field->drawCollLines();
      DrawRectangleLinesEx(camera.screen_area, 1, GREEN);
    } 
    #endif // !NDEBUG
  }
  EndMode2D();

  if (!Game::debugInfo()) {
    DrawTextureV(vignette, {0, 0}, WHITE);
  }

  if (panel_mode) {
    panel->draw();
  }

  if (sequence != nullptr) {
    sequence->draw();
  }

  #ifndef NDEBUG
  CommandSystem::drawBuffer();
  if (Game::debugInfo()) drawSessionInfo();
  #endif // !NDEBUG
}

bool fieldAlgorithm(unique_ptr<Entity> &e1, unique_ptr<Entity> &e2) {
  if (e1->entity_type != e2->entity_type) {
    return e1->entity_type > e2->entity_type;
  }
  else if (e1->position.y != e2->position.y) {
    return e1->position.y < e2->position.y; 
  } 
  else {
    float e1_area = e1->bounding_box.scale.x * e1->bounding_box.scale.y;
    float e2_area = e2->bounding_box.scale.x * e2->bounding_box.scale.y;
    return e1_area > e2_area;
  }
}

#ifndef NDEBUG
void FieldScene::drawSessionInfo() {
  Font *font = &Game::sm_font;
  int text_size = Game::sm_font.baseSize;
  float base_x = 420;
  float y = 4;
  float spacing = 9;

  string text = TextFormat("Session ID: %i", session->file_id);
  Vector2 position = TextUtils::alignRight(text.c_str(), {base_x, y}, 
                                           *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Current Map: %s", session->map_name);
  position = TextUtils::alignRight(text.c_str(), {base_x, y}, 
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Previous Map: %s", session->prev_map1);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Oldest Map: %s", session->prev_map2);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Location: %s", session->location);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Supplies: %03i", session->supplies);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Playtime: %00.03f", Game::playtime());
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  Character *player = &session->player;
  text = TextFormat("%s Injury: %i", player->name, player->injury);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  Character *companion = &session->companion;
  text = TextFormat("%s Injury: %i", companion->name, companion->injury);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Common Data: %i / %i", session->common_count, 
                    session->common_limit);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Enemy Data: %i / %i", session->enemy_count, 
                    session->enemy_limit);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
  y += spacing;

  text = TextFormat("Persuing Enemy: %i", EnemyActor::pursuing_enemy);
  position = TextUtils::alignRight(text.c_str(), {base_x, y},
                                   *font, -3, 0);
  DrawTextEx(*font, text.c_str(), position, text_size, -3, GREEN);
}
#endif // !NDEBUG
