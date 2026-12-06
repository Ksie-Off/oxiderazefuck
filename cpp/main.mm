#include "includes.hpp"
#include "interface/rendering/imgui/opensans_cyrillic.hpp"


#define kWidth  [UIScreen mainScreen].bounds.size.width
#define kHeight [UIScreen mainScreen].bounds.size.height
#define kScale [UIScreen mainScreen].scale

static bool MenDeal = false;
static uintptr_t g_bind_touch_id = 0;
static bool g_bind_dragging = false;

@interface OverlayMTKView : MTKView
@end

@implementation OverlayMTKView

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
    if (MenDeal)
        return self;

    if (c_aimbot::bind_hit((float)point.x, (float)point.y,
                           (float)self.bounds.size.width, (float)self.bounds.size.height))
        return self;

    return nil;
}

@end

@interface ImGuiDrawView () <MTKViewDelegate>
@property (nonatomic, strong) id <MTLDevice> device;
@property (nonatomic, strong) id <MTLCommandQueue> commandQueue;
@end

@implementation ImGuiDrawView



- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil
{
    self = [super initWithNibName:nibNameOrNil bundle:nibBundleOrNil];
    _device = MTLCreateSystemDefaultDevice();
    _commandQueue = [_device newCommandQueue];

    if (!self.device) abort();

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsClassic();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.Colors[ImGuiCol_Text] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.10f, 0.92f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.22f, 0.22f, 0.22f, 1.0f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
    style.Colors[ImGuiCol_Border] = ImVec4(1.0f, 1.0f, 1.0f, 0.15f);

    ImFont* font = io.Fonts->AddFontFromMemoryCompressedTTF((void*)Honkai_compressed_data, Honkai_compressed_size, 45.0f, NULL, io.Fonts->GetGlyphRangesDefault());

    ImFontConfig esp_font_cfg;
    esp_font_cfg.FontDataOwnedByAtlas = false;
    c_esp::esp_font = io.Fonts->AddFontFromMemoryTTF((void*)opensans_cyrillic_data, (int)opensans_cyrillic_size, 15.0f, &esp_font_cfg, io.Fonts->GetGlyphRangesCyrillic());

    ImGui_ImplMetal_Init(_device);
    return self;
}

+ (void)showChange:(BOOL)open
{
    MenDeal = open;
    g_bind_touch_id = 0;
    g_bind_dragging = false;
    c_aimbot::set_bind_down(false);
    c_aimbot::set_bind_active(false);
}

+ (void)toggleMenu
{
    MenDeal = !MenDeal;
    g_bind_touch_id = 0;
    g_bind_dragging = false;
    c_aimbot::set_bind_down(false);
    c_aimbot::set_bind_active(false);
}

+ (BOOL)menuOpen
{
    return MenDeal;
}

- (MTKView *)mtkView
{
    return (MTKView *)self.view;
}

- (void)loadView
{
    CGFloat w = [UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.width;
    CGFloat h = [UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.height;
    self.view = [[OverlayMTKView alloc] initWithFrame:CGRectMake(0, 0, w, h)];
}

- (void)viewDidLoad {
 [super viewDidLoad];
    self.mtkView.device = self.device;
    self.mtkView.delegate = self;
    self.mtkView.clearColor = MTLClearColorMake(0, 0, 0, 0);
    self.mtkView.backgroundColor = [UIColor colorWithRed:0 green:0 blue:0 alpha:0];
    self.mtkView.clipsToBounds = YES;
    self.mtkView.multipleTouchEnabled = YES;
    self.mtkView.exclusiveTouch = NO;
    self.view.multipleTouchEnabled = YES;
    self.view.exclusiveTouch = NO;
}

#pragma mark - Interaction
- (void)updateIOWithTouchEvent:(UIEvent *)event
{
    CGFloat width = self.view.bounds.size.width;
    CGFloat height = self.view.bounds.size.height;

    if (!MenDeal) {
        for (UITouch *touch in event.allTouches) {
            uintptr_t touch_id = (uintptr_t)touch;
            CGPoint point = [touch locationInView:self.view];

            if (touch.phase == UITouchPhaseBegan) {
                if (c_aimbot::bind_hit((float)point.x, (float)point.y, (float)width, (float)height)) {
                    g_bind_touch_id = touch_id;
                    c_aimbot::set_bind_down(true);
                }
            } else if (touch.phase == UITouchPhaseMoved) {
                if (touch_id == g_bind_touch_id) {
                    c_aimbot::set_bind_down(c_aimbot::bind_hit((float)point.x, (float)point.y,
                                                               (float)width, (float)height));
                }
            } else if (touch.phase == UITouchPhaseEnded || touch.phase == UITouchPhaseCancelled) {
                if (touch_id == g_bind_touch_id) {
                    g_bind_touch_id = 0;
                    c_aimbot::set_bind_down(false);
                }
            }
        }

        return;
    }

    ImGuiIO &io = ImGui::GetIO();

    for (UITouch *touch in event.allTouches) {
        uintptr_t touch_id = (uintptr_t)touch;
        CGPoint point = [touch locationInView:self.view];

        if (touch.phase == UITouchPhaseBegan && !g_bind_dragging &&
            c_aimbot::bind_hit((float)point.x, (float)point.y, (float)width, (float)height)) {
            g_bind_touch_id = touch_id;
            g_bind_dragging = true;
            c_aimbot::set_bind_down(false);
            c_aimbot::set_bind_active(false);
            c_aimbot::set_bind_position((float)point.x, (float)point.y, (float)width, (float)height);
            io.MouseDown[0] = false;
            return;
        }

        if (touch.phase == UITouchPhaseMoved && touch_id == g_bind_touch_id) {
            c_aimbot::set_bind_position((float)point.x, (float)point.y, (float)width, (float)height);
            io.MouseDown[0] = false;
            return;
        }

        if ((touch.phase == UITouchPhaseEnded || touch.phase == UITouchPhaseCancelled) &&
            touch_id == g_bind_touch_id) {
            g_bind_touch_id = 0;
            g_bind_dragging = false;
            io.MouseDown[0] = false;
            return;
        }
    }

    if (g_bind_dragging) {
        io.MouseDown[0] = false;
        return;
    }

    UITouch *anyTouch = event.allTouches.anyObject;
    CGPoint touchLocation = [anyTouch locationInView:self.view];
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

    MTLRenderPassDescriptor* renderPassDescriptor = view.currentRenderPassDescriptor;
    if (renderPassDescriptor != nil)
    {

        id <MTLRenderCommandEncoder> renderEncoder = [commandBuffer renderCommandEncoderWithDescriptor:renderPassDescriptor];
        [renderEncoder pushDebugGroup:@"imgui base"];

        ImGui_ImplMetal_NewFrame(renderPassDescriptor);
        ImGui::NewFrame();

        ImFont* font = ImGui::GetFont();
        font->Scale = 15.f / font->FontSize;

        if (MenDeal)
        {
            CGFloat x = (([UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.width) - 280) / 2;
            CGFloat y = (([UIApplication sharedApplication].windows[0].rootViewController.view.frame.size.height) - 380) / 2;

            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(280, 380), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(220, 200), ImVec2(600, 800));

            ImGui::Begin("raze", &MenDeal);

            ImGui::Checkbox("Enable", &esp_cfg.enabled);
            ImGui::Checkbox("Box", &esp_cfg.box);
            ImGui::Checkbox("Name", &esp_cfg.name);
            ImGui::Checkbox("Distance", &esp_cfg.distance);

            ImGui::Separator();

            ImGui::PushID("aim");
            ImGui::Checkbox("Enable", &aimbot_cfg.enabled);
            ImGui::Checkbox("Show FOV", &aimbot_cfg.show_fov);
            ImGui::Checkbox("Bind", &aimbot_cfg.bind);
            ImGui::SliderFloat("FOV", &aimbot_cfg.fov, 0.0f, 120.0f, "%.0f");
            ImGui::SliderFloat("Smooth", &aimbot_cfg.smooth, 1.0f, 20.0f, "%.1f");

            const char* bind_modes[] = { "Hold", "Toggle" };
            ImGui::Combo("Mode", &aimbot_cfg.bind_mode, bind_modes, 2);
            ImGui::Checkbox("Magic Bullet", &aimbot_cfg.magic_bullet);
            if (aimbot_cfg.magic_bullet)
                ImGui::SliderFloat("Magic Dist", &aimbot_cfg.magic_distance, 10.0f, 500.0f, "%.0f");
            ImGui::PopID();

            ImGui::Separator();

            ImGui::Checkbox("Unlock FPS", &misc_cfg.unlock_fps);

            ImGui::End();
        }

        c_esp::draw(io.DisplaySize.x, io.DisplaySize.y);

        if (!MenDeal)
            c_aimbot::draw_fov(io.DisplaySize.x, io.DisplaySize.y);

        c_aimbot::draw_bind(io.DisplaySize.x, io.DisplaySize.y);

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
