#ifndef OFFSETS_HPP
#define OFFSETS_HPP

#include <cstdint>

namespace off {

constexpr uintptr_t PM_ON_ENABLE = 0x1E62D90;
constexpr uintptr_t PM_ON_DISABLE = 0x1E62E30;
constexpr uintptr_t PM_ON_START_LOCAL = 0x1E64154;
constexpr uintptr_t PM_UPDATE = 0x1E62E64;
constexpr uintptr_t PM_GET_LOCAL = 0x1E4F508;
constexpr uintptr_t GAME_GET_WORLD_CAMERA = 0x1E4F818;
constexpr uintptr_t PM_GET_EYES = 0x1E6756C;
constexpr uintptr_t PM_GET_HEALTH = 0x1E62944;
constexpr uintptr_t PM_GET_IS_ALIVE = 0x1E60088;
constexpr uintptr_t PM_RPC_FORCE_POSITION = 0x1E658F4;
constexpr uintptr_t MOUSELOOK_UPDATE = 0x1E20810;

constexpr uintptr_t CC_TELEPORT_TO = 0x1E42FA4;
constexpr uintptr_t CC_WAS_VALID_SPEED = 0x1E427D0;

constexpr uintptr_t PW_CMD_VERIFY_SHOT = 0x1F2F288;
constexpr uintptr_t PW_CMD_VERIFY_HIT = 0x1F2F4C8;
constexpr uintptr_t PW_CMD_TRY_LAUNCH = 0x1F2F6A8;
constexpr uintptr_t PB_IS_UNLOCKED = 0x1F2BDA8;
constexpr uintptr_t ITEMEX_SET_DURABILITY = 0x1DC9E18;
constexpr uintptr_t WEAPONSHAKE_SHAKE = 0x1E1FCD0;

constexpr uintptr_t CAMERA_GET_MAIN = 0x350AADC;
constexpr uintptr_t CAMERA_W2S = 0x350A570;
constexpr uintptr_t CAMERA_PIXEL_WIDTH = 0x3509C94;
constexpr uintptr_t CAMERA_PIXEL_HEIGHT = 0x3509CD4;

constexpr uintptr_t COMPONENT_GET_TRANSFORM = 0x352F234;
constexpr uintptr_t TRANSFORM_GET_POSITION = 0x3539614;
constexpr uintptr_t TRANSFORM_GET_FORWARD = 0x3539B44;
constexpr uintptr_t TRANSFORM_SET_ROTATION = 0x35398CC;
constexpr uintptr_t TRANSFORM_GET_CHILD_COUNT = 0x353B120;
constexpr uintptr_t TRANSFORM_GET_CHILD = 0x353B5A8;

constexpr uintptr_t OBJECT_GET_NAME = 0x35338C0;
constexpr uintptr_t OBJECT_FIND_OBJECTS = 0x353440C;
constexpr uintptr_t OBJECT_FIND_OBJECTS_INACTIVE = 0x3534490;
constexpr uintptr_t GAMEOBJECT_FIND_BY_TAG = 0x35302B0;
constexpr uintptr_t GAMEOBJECT_GET_COMPONENT = 0x352F338;
constexpr uintptr_t GAMEOBJECT_GET_COMPONENT_IN_CHILDREN = 0x352F46C;
constexpr uintptr_t GAMEOBJECT_GET_COMPONENT_IN_PARENT = 0x352F550;
constexpr uintptr_t OBJECT_GET_TYPE = 0x2D93AF8;
constexpr uintptr_t TYPE_GET_TYPE = 0x2D6B5CC;
constexpr uintptr_t TIME_GET_TIME = 0x3536FC8;
constexpr uintptr_t TIME_GET_FRAME_COUNT = 0x35371F0;
constexpr uintptr_t APP_SET_TARGET_FRAME_RATE = 0x350802C;

constexpr uintptr_t PM_CHARACTER_CONTROLLER = 0x60;
constexpr uintptr_t PM_MOUSELOOK = 0x70;
constexpr uintptr_t PM_PLAYER_EVENT_HANDLER = 0x78;
constexpr uintptr_t PM_PLAYER_DEATH_HANDLER = 0x80;
constexpr uintptr_t PM_INVENTORY = 0x98;
constexpr uintptr_t PM_VITALS = 0xB0;
constexpr uintptr_t PM_WEAPON = 0xD8;
constexpr uintptr_t PM_CHARACTER_MODEL = 0x110;
constexpr uintptr_t PM_CAMERA_MANAGER = 0x118;
constexpr uintptr_t PM_NICKLABEL = 0x120;
constexpr uintptr_t PM_WEAPONS = 0x148;
constexpr uintptr_t PM_DISPLAY_NAME = 0x170;
constexpr uintptr_t PM_USER_ID = 0x180;

constexpr uintptr_t PEH_DISPLAY_NAME = 0x80;
constexpr uintptr_t PEH_HEALTH = 0x88;
constexpr uintptr_t PEH_MOVEMENT_INPUT = 0xF8;
constexpr uintptr_t PEH_EQUIPPED_ITEM = 0x158;
constexpr uintptr_t PEH_RUN = 0x1E0;

constexpr uintptr_t PDH_DEATH = 0xD0;
constexpr uintptr_t VITALS_MAX_HEALTH = 0x80;
constexpr uintptr_t CM_MODEL = 0x18;
constexpr uintptr_t CAMERA_MANAGER_CAMERA = 0x18;

constexpr uintptr_t NICKLABEL_NICKNAME = 0x30;
constexpr uintptr_t NICKLABEL_PLAYER_ID = 0x38;
constexpr uintptr_t NICKLABEL_IS_FRIEND = 0x80;
constexpr uintptr_t NICKLABEL_LOCAL_NICK = 0xA0;
constexpr uintptr_t UI_TEXT_TEXT = 0xD8;

constexpr uintptr_t INVENTORY_PLAYER_HEAD = 0x98;
constexpr uintptr_t PLAYER_WEAPON_ID = 0x90;

constexpr uintptr_t VALUE_CURRENT = 0x20;
constexpr uintptr_t ACTIVITY_ACTIVE = 0x10;

constexpr uintptr_t ML_LOOK_ROOT = 0x20;
constexpr uintptr_t ML_PLAYER_ROOT = 0x28;
constexpr uintptr_t ML_LOOK_ANGLES = 0x48;
constexpr uintptr_t ML_CURRENT_LOOK = 0x50;

constexpr uintptr_t CC_CROUCH_SPEED = 0xB0;

constexpr uintptr_t NB_NET_IDENTITY = 0x38;
constexpr uintptr_t NI_NET_ID = 0x28;

constexpr uintptr_t FPHITSCAN_NORMAL_SPREAD = 0xBC;
constexpr uintptr_t FPHITSCAN_AIM_SPREAD = 0xC0;

constexpr uintptr_t ITEM_ITEM_DATA = 0x28;
constexpr uintptr_t ITEMDATA_DISPLAY_PHRASE = 0x20;
constexpr uintptr_t ITEMDATA_NAME = 0x10;
constexpr uintptr_t PHRASE_ENGLISH = 0x18;

constexpr uintptr_t HITBOX_MINEABLE = 0x38;
constexpr uintptr_t HITBOX_ID = 0x44;

constexpr uintptr_t ARRAY_LENGTH = 0x18;
constexpr uintptr_t ARRAY_DATA = 0x20;

constexpr uintptr_t SIMULATION_FRAME_COUNT = 0x60;

}

#endif
