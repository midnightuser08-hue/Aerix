#import "EngineView.h"
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include "../engine/App.hpp"
#include <memory>

// Эта вьюха — единственное место, где ObjC-объекты (id<MTLDevice>, CAMetalLayer*)
// "превращаются" в указатели metal-cpp через (__bridge ...). Бридж не передаёт
// владение: ARC по-прежнему управляет временем жизни через свойства ниже,
// а App/Renderer только вызывают методы через эти указатели, ничего не релизя.
@interface EngineView ()
@property(nonatomic, strong) id<MTLDevice> mtlDevice;
@property(nonatomic, strong) CADisplayLink* displayLink;
@end

@implementation EngineView {
    std::unique_ptr<App> _app;
    CFTimeInterval _startTime;
}

+ (Class)layerClass { return [CAMetalLayer class]; }

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.mtlDevice = MTLCreateSystemDefaultDevice();
        CAMetalLayer* layer = (CAMetalLayer*)self.layer;
        layer.device = self.mtlDevice;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.framebufferOnly = YES;
        self.contentScaleFactor = UIScreen.mainScreen.scale;
        self.multipleTouchEnabled = NO;

        _app = std::make_unique<App>();
        _app->attach((__bridge MTL::Device*)self.mtlDevice, (__bridge CA::MetalLayer*)layer);
        _startTime = CACurrentMediaTime();
        [self resize];

        self.displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
        [self.displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    }
    return self;
}

- (void)dealloc {
    [self.displayLink invalidate];
}

- (void)layoutSubviews {
    [super layoutSubviews];
    [self resize];
}

- (void)resize {
    _app->onResize(float(self.bounds.size.width), float(self.bounds.size.height), float(self.contentScaleFactor));
}

- (void)tick {
    _app->tick(CACurrentMediaTime() - _startTime);
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    CGPoint p = [touches.anyObject locationInView:self];
    _app->onTouchBegan(float(p.x), float(p.y), CACurrentMediaTime() - _startTime);
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    CGPoint p = [touches.anyObject locationInView:self];
    _app->onTouchMoved(float(p.x), float(p.y));
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    CGPoint p = [touches.anyObject locationInView:self];
    _app->onTouchEnded(float(p.x), float(p.y), CACurrentMediaTime() - _startTime);
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self touchesEnded:touches withEvent:event];
}

@end
