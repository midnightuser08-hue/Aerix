#import <UIKit/UIKit.h>

// Единственная Objective-C вьюха проекта: держит CAMetalLayer и CADisplayLink,
// пересылает тики/тачи в App (engine/App.hpp) — дальше всё на чистом C++.
@interface EngineView : UIView
@end
