#pragma once

#if defined(__APPLE__) && defined(__OBJC__)
#import <UIKit/UIKit.h>

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>

@property (strong, nonatomic) UIWindow *window;

@end
#endif
