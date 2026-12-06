#include "includes.hpp"


#define kWidth  [UIScreen mainScreen].bounds.size.width
#define kHeight [UIScreen mainScreen].bounds.size.height
#define kScale [UIScreen mainScreen].scale

@interface ImGuiDrawView () <MTKViewDelegate>
@property (nonatomic, strong) id <MTLDevice> device;
@property (nonatomic, strong) id <MTLCommandQueue> commandQueue;
@end

@implementation ImGuiDrawView



static bool MenDeal = true;

- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil
{
    self = [super initWithNibName:nibNameOrNil bundle:nibBundleOrNil];
    _device = MTLCreateSystemDefaultDevice();
    _commandQueue = [_device newCommandQueue];

    if (!self.device) abort();

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsClassic();
    ImFont* font = io.Fonts->AddFontFromMemoryCompressedTTF((void*)Honkai_compressed_data, Honkai_compressed_size, 45.0f, NULL, io.Fonts->GetGlyphRangesDefault());

    const char* system_fonts[] = {
        "/System/Library/Fonts/Helvetica.ttc",
        "/System/Library/Fonts/HelveticaNeue.ttc",
        "/System/Library/Fonts/CoreUI/SFUIText-Regular.otf",
        "/System/Library/Fonts/Core/SFUIText-Regular.otf",
        "/System/Library/Fonts/SFUIText-Regular.otf",
        NULL
    };
    for (int i = 0; system_fonts[i] != NULL && c_esp::esp_font == NULL; ++i) {
        ImFont* esp_font = io.Fonts->AddFontFromFileTTF(system_fonts[i], 15.0f, NULL, io.Fonts->GetGlyphRangesCyrillic());
        if (esp_font)
            c_esp::esp_font = esp_font;
    }

    ImGui_ImplMetal_Init(_device);
    return self;
}

+ (void)showChange:(BOOL)open
{
    MenDeal = open;
}

- (MTKView *)mtkView
{
    return (MTKView *)self.view;
}

- (void)loadView
{
    CGFloat w = [UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.width;
    CGFloat h = [UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.height;
    self.view = [[MTKView alloc] initWithFrame:CGRectMake(0, 0, w, h)];
}

- (void)viewDidLoad {
 [super viewDidLoad];
    self.mtkView.device = self.device;
    self.mtkView.delegate = self;
    self.mtkView.clearColor = MTLClearColorMake(0, 0, 0, 0);
    self.mtkView.backgroundColor = [UIColor colorWithRed:0 green:0 blue:0 alpha:0];
    self.mtkView.clipsToBounds = YES;
}

#pragma mark - Interaction
- (void)updateIOWithTouchEvent:(UIEvent *)event
{
    UITouch *anyTouch = event.allTouches.anyObject;
    CGPoint touchLocation = [anyTouch locationInView:self.view];
    ImGuiIO &io = ImGui::GetIO();
    io.MousePos = ImVec2(touchLocation.x, touchLocation.y);

    BOOL hasActiveTouch = NO;
    for (UITouch *touch in event.allTouches)
    {
        if (touch.phase != UITouchPhaseEnded && touch.phase != UITouchPhaseCancelled)
        {
            hasActiveTouch = YES;
            break;
        }
    }
    io.MouseDown[0] = hasActiveTouch;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    [self updateIOWithTouchEvent:event];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    [self updateIOWithTouchEvent:event];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    [self updateIOWithTouchEvent:event];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    [self updateIOWithTouchEvent:event];
}

#pragma mark - MTKViewDelegate

- (void)drawInMTKView:(MTKView*)view
{

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize.x = view.bounds.size.width;
    io.DisplaySize.y = view.bounds.size.height;

    CGFloat framebufferScale = view.window.screen.scale ?: UIScreen.mainScreen.scale;
    io.DisplayFramebufferScale = ImVec2(framebufferScale, framebufferScale);
    io.DeltaTime = 1 / float(view.preferredFramesPerSecond ?: 120);

    c_game::set_screen_size((float)view.bounds.size.width, (float)view.bounds.size.height);

    id<MTLCommandBuffer> commandBuffer = [self.commandQueue commandBuffer];

    [self.view setUserInteractionEnabled:(MenDeal ? YES : NO)];

    MTLRenderPassDescriptor* renderPassDescriptor = view.currentRenderPassDescriptor;
    if (renderPassDescriptor != nil)
    {

        id <MTLRenderCommandEncoder> renderEncoder = [commandBuffer renderCommandEncoderWithDescriptor:renderPassDescriptor];
        [renderEncoder pushDebugGroup:@"imgui base"];

        ImGui_ImplMetal_NewFrame(renderPassDescriptor);
        ImGui::NewFrame();

        ImFont* font = ImGui::GetFont();
        font->Scale = 15.f / font->FontSize;

        CGFloat x = (([UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.width) - 360) / 2;
        CGFloat y = (([UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.height) - 300) / 2;

        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(560, 420), ImGuiCond_FirstUseEver);

        if (MenDeal)
        {

            ImGui::Begin("imgui base", &MenDeal);
            ImGui::Text("UnityFramework addr - %p", (void*)(base ? base->unity_base : 0));

            if (ImGui::BeginTabBar("##tabs"))
            {
                if (ImGui::BeginTabItem("Combat"))
                {
                    ImGui::Checkbox("Aimbot", &aimbot_cfg.enabled);
                    ImGui::Checkbox("Show FOV", &aimbot_cfg.show_fov);
                    ImGui::SliderFloat("FOV", &aimbot_cfg.fov, 10.0f, 1200.0f, "%.0f");
                    ImGui::SliderFloat("Smooth", &aimbot_cfg.smooth, 1.0f, 20.0f, "%.1f");
                    ImGui::SliderFloat("Aim distance", &aimbot_cfg.aim_distance, 10.0f, 500.0f, "%.0f m");
                    ImGui::Checkbox("Ignore friends", &aimbot_cfg.ignore_friends);

                    ImGui::Separator();
                    ImGui::Checkbox("AimKill", &aimbot_cfg.aim_kill);
                    ImGui::Checkbox("AimTools", &aimbot_cfg.aim_tools);
                    ImGui::SliderFloat("Prediction", &aimbot_cfg.predict_ms, 0.0f, 500.0f, "%.0f ms");

                    ImGui::Separator();
                    ImGui::Checkbox("Magic bullet", &aimbot_cfg.magic_bullet);
                    ImGui::SliderFloat("Magic distance", &aimbot_cfg.magic_distance, 10.0f, 500.0f, "%.0f m");

                    ImGui::Separator();
                    ImGui::Checkbox("No Recoil", &aimbot_cfg.no_recoil);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Visuals"))
                {
                    ImGui::Checkbox("Enable ESP", &esp_cfg.enabled);
                    ImGui::Checkbox("Box", &esp_cfg.box);
                    ImGui::Checkbox("Line", &esp_cfg.line);
                    ImGui::Checkbox("Name", &esp_cfg.name);
                    ImGui::Checkbox("Weapon", &esp_cfg.weapon);
                    ImGui::Checkbox("Health", &esp_cfg.health);
                    ImGui::Checkbox("Distance", &esp_cfg.distance);
                    ImGui::Checkbox("Skeleton", &esp_cfg.skeleton);
                    ImGui::Checkbox("Player ID", &esp_cfg.player_id);
                    ImGui::Checkbox("China hat", &esp_cfg.china_hat);
                    ImGui::Checkbox("Player count", &esp_cfg.count);
                    ImGui::SliderFloat("Max distance", &esp_cfg.max_distance, 10.0f, 2000.0f, "%.0f m");
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("ESP Style"))
                {
                    const char* box_types[] = { "Corner", "Rounded" };
                    const char* line_from[] = { "Bottom", "Top", "Center" };
                    const char* hp_styles[] = { "Bar", "Text", "Both" };
                    const char* count_styles[] = { "Text", "Number" };

                    ImGui::Combo("Box type", &esp_cfg.box_type, box_types, 2);
                    ImGui::Combo("Line from", &esp_cfg.line_from, line_from, 3);
                    ImGui::Combo("HP style", &esp_cfg.hp_style, hp_styles, 3);
                    ImGui::Combo("Count style", &esp_cfg.count_style, count_styles, 2);

                    ImGui::SliderFloat("Box thickness", &esp_cfg.box_thickness, 0.5f, 5.0f, "%.1f");
                    ImGui::SliderFloat("Line thickness", &esp_cfg.line_thickness, 0.5f, 5.0f, "%.1f");
                    ImGui::SliderFloat("Font scale", &esp_cfg.font_scale, 0.5f, 2.0f, "%.2f");
                    ImGui::Checkbox("Text shadow", &esp_cfg.font_shadow);

                    ImGui::Separator();
                    ImGui::ColorEdit4("Box color", esp_cfg.color_box);
                    ImGui::ColorEdit4("Line color", esp_cfg.color_line);
                    ImGui::ColorEdit4("Name color", esp_cfg.color_name);
                    ImGui::ColorEdit4("Weapon color", esp_cfg.color_weapon);
                    ImGui::ColorEdit4("Distance color", esp_cfg.color_distance);
                    ImGui::ColorEdit4("Health color", esp_cfg.color_health);
                    ImGui::ColorEdit4("Skeleton color", esp_cfg.color_skeleton);
                    ImGui::ColorEdit4("ID color", esp_cfg.color_id);
                    ImGui::ColorEdit4("Hat color", esp_cfg.color_hat);
                    ImGui::ColorEdit4("Count color", esp_cfg.color_count);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("PvE"))
                {
                    ImGui::Checkbox("Farm ESP", &farm_cfg.enabled);
                    ImGui::Checkbox("Stone", &farm_cfg.stone);
                    ImGui::Checkbox("Sulfur", &farm_cfg.sulfur);
                    ImGui::Checkbox("Iron", &farm_cfg.iron);
                    ImGui::Checkbox("Tree", &farm_cfg.tree);
                    ImGui::Checkbox("Barrel", &farm_cfg.barrel);
                    ImGui::SliderFloat("Ore distance", &farm_cfg.ore_distance, 10.0f, 1000.0f, "%.0f m");

                    ImGui::Separator();
                    ImGui::Checkbox("Auto Farm", &farm_cfg.autofarm);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Movement"))
                {
                    ImGui::Checkbox("Crouch speed", &movement_cfg.crouch_speed_enabled);
                    ImGui::SliderFloat("Speed", &movement_cfg.crouch_speed, 1.0f, 100.0f, "%.1f");

                    ImGui::Separator();
                    ImGui::Checkbox("Noclip", &movement_cfg.noclip);
                    ImGui::Checkbox("Freeze", &movement_cfg.freeze);

                    ImGui::Separator();
                    ImGui::Checkbox("Telekill", &movement_cfg.telekill);
                    ImGui::SliderFloat("Telekill distance", &movement_cfg.telekill_distance, 5.0f, 200.0f, "%.0f m");
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Game"))
                {
                    ImGui::Checkbox("Unlock all researches", &world_cfg.unlock_items);
                    ImGui::Checkbox("Unbreaking tools", &world_cfg.unbreaking_tools);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Debug"))
                {
                    c_esp::draw_debug(io.DisplaySize.x, io.DisplaySize.y);
                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }

            ImGui::End();
        }

        c_esp::draw(io.DisplaySize.x, io.DisplaySize.y);
        c_farm::draw(io.DisplaySize.x, io.DisplaySize.y);
        c_aimbot::draw_fov(io.DisplaySize.x, io.DisplaySize.y);
        c_movement::draw_pad(io.DisplaySize.x, io.DisplaySize.y);

        ImGui::Render();
        ImDrawData* draw_data = ImGui::GetDrawData();
        ImGui_ImplMetal_RenderDrawData(draw_data, commandBuffer, renderEncoder);

        [renderEncoder popDebugGroup];
        [renderEncoder endEncoding];

        [commandBuffer presentDrawable:view.currentDrawable];
    }

    [commandBuffer commit];
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size
{

}

void start_thread()
{
    base = new c_base();
    c_game::start();
}

void __attribute__((constructor)) initialize() {
    std::thread(start_thread).detach();
}


@end
