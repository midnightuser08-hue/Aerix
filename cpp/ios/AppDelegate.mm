#import "AppDelegate.h"
#import "EngineView.h"

@implementation AppDelegate

- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary*)launchOptions {
    self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    EngineView* view = [[EngineView alloc] initWithFrame:self.window.bounds];
    UIViewController* vc = [UIViewController new];
    vc.view = view;
    self.window.rootViewController = vc;
    [self.window makeKeyAndVisible];
    return YES;
}

@end
