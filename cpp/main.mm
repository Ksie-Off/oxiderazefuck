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
    
    id<MTLCommandBuffer> commandBuffer = [self.commandQueue commandBuffer];

    static bool show_s0_active = false;
        
    [self.view setUserInteractionEnabled:(MenDeal ? YES : NO)];

        MTLRenderPassDescriptor* renderPassDescriptor = view.currentRenderPassDescriptor;
        if (renderPassDescriptor != nil)
        {

            id <MTLRenderCommandEncoder> renderEncoder = [commandBuffer renderCommandEncoderWithDescriptor:renderPassDescriptor];
            [renderEncoder pushDebugGroup:@"imgui base"];

            ImGui_ImplMetal_NewFrame(renderPassDescriptor);
            ImGui::NewFrame();

            c_aimbot::update();
            c_movement::update();
            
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
                        ImGui::Checkbox("Enable Aimbot", &aimbot_cfg.enabled);
                        ImGui::Checkbox("Show FOV", &aimbot_cfg.show_fov);
                        ImGui::SliderFloat("FOV", &aimbot_cfg.fov, 10.0f, 600.0f, "%.0f");
                        ImGui::SliderFloat("Smooth", &aimbot_cfg.smooth, 1.0f, 20.0f, "%.1f");
                        ImGui::Checkbox("NoRecoil", &aimbot_cfg.no_recoil);
                        ImGui::EndTabItem();
                    }

                    if (ImGui::BeginTabItem("Visuals"))
                    {
                        ImGui::Checkbox("Enable ESP", &esp_cfg.enabled);
                        ImGui::Checkbox("Name", &esp_cfg.name);
                        ImGui::Checkbox("Weapon", &esp_cfg.weapon);
                        ImGui::Checkbox("Health", &esp_cfg.health);
                        ImGui::Checkbox("Distance", &esp_cfg.distance);
                        ImGui::Checkbox("Skeleton", &esp_cfg.skeleton);
                        ImGui::SliderFloat("Max distance", &esp_cfg.max_distance, 50.0f, 2000.0f, "%.0f m");
                        ImGui::EndTabItem();
                    }

                    if (ImGui::BeginTabItem("Movement"))
                    {
                        ImGui::Checkbox("Crouch speed", &movement_cfg.crouch_speed_enabled);
                        ImGui::SliderFloat("Speed", &movement_cfg.crouch_speed, 1.0f, 100.0f, "%.0f");
                        ImGui::EndTabItem();
                    }

                    ImGui::EndTabBar();
                }

                ImGui::Separator();

                if (ImGui::CollapsingHeader("Debug"))
                    c_esp::draw_debug();

                ImGui::End();
            }

            c_esp::draw();
            c_aimbot::draw_fov();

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
}

void __attribute__((constructor)) initialize() {
    std::thread(start_thread).detach();
}


@end

