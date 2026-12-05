#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#import <Foundation/Foundation.h>
#include <thread>

#import "interface/rendering/objective/ImGuiDrawView.h"
#import "interface/rendering/imgui/imgui.h"
#import "interface/rendering/imgui/imgui_impl_metal.h"
#import "interface/rendering/imgui/Honkai.h"

#include "hooks/dobby.h"

#include "sdk/framework/c_framework.hpp"
#include "sdk/base/c_base.hpp"
#include "sdk/math/c_vector.hpp"
#include "sdk/camera/c_camera.hpp"
#include "sdk/players/c_player.hpp"

#include "features/combat/c_aimbot.hpp"
#include "features/visuals/c_esp.hpp"
#include "features/movement/c_movement.hpp"
