#if defined(__APPLE__) && defined(__OBJC__)
#import "AppDelegate.h"
#import "SceneDelegate.h"
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"

@implementation AppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    (void)application;
    (void)launchOptions;
    // Janela e rootViewController sao gerenciados exclusivamente pelo SceneDelegate (UIScene Lifecycle).
    return YES;
}

- (UISceneConfiguration *)application:(UIApplication *)application
configurationForConnectingSceneSession:(UISceneSession *)connectingSceneSession
                               options:(UISceneConnectionOptions *)options {
    (void)application;
    (void)options;
    UISceneConfiguration *config = [[UISceneConfiguration alloc] initWithName:@"Default Configuration"
                                                                 sessionRole:connectingSceneSession.role];
    config.delegateClass = [SceneDelegate class];
    return config;
}

- (void)application:(UIApplication *)application didDiscardSceneSessions:(NSSet<UISceneSession *> *)sceneSessions {
    (void)application;
    (void)sceneSessions;
}

- (void)applicationWillTerminate:(UIApplication *)application {
    (void)application;
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
}

@end
#endif
