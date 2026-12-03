#if defined(__APPLE__) && defined(__OBJC__)
#import "SceneDelegate.h"
#import "BO1ViewController.h"

static BO1ViewController *s_sharedRootViewController = nil;

@implementation SceneDelegate

- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)connectionOptions {
    (void)session;
    (void)connectionOptions;

    if (![scene isKindOfClass:[UIWindowScene class]]) {
        return;
    }

    UIWindowScene *windowScene = (UIWindowScene *)scene;
    if (self.window == nil) {
        self.window = [[UIWindow alloc] initWithWindowScene:windowScene];
    } else if (self.window.windowScene != windowScene) {
        self.window.windowScene = windowScene;
    }

    if (s_sharedRootViewController == nil) {
        s_sharedRootViewController = [[BO1ViewController alloc] init];
    }

    if (self.window.rootViewController != s_sharedRootViewController) {
        self.window.rootViewController = s_sharedRootViewController;
    }

    [self.window makeKeyAndVisible];
}

- (BO1ViewController *)activeBO1ViewController {
    if ([self.window.rootViewController isKindOfClass:[BO1ViewController class]]) {
        return (BO1ViewController *)self.window.rootViewController;
    }
    return s_sharedRootViewController;
}

- (void)sceneDidDisconnect:(UIScene *)scene {
    (void)scene;
    BO1ViewController *vc = [self activeBO1ViewController];
    if (vc) {
        [vc pauseRenderingAndAudioForBackground];
    }
}

- (void)sceneDidBecomeActive:(UIScene *)scene {
    (void)scene;
    BO1ViewController *vc = [self activeBO1ViewController];
    if (vc) {
        [vc resumeRenderingAndAudioFromBackground];
    }
}

- (void)sceneWillResignActive:(UIScene *)scene {
    (void)scene;
    BO1ViewController *vc = [self activeBO1ViewController];
    if (vc) {
        [vc pauseRenderingAndAudioForBackground];
    }
}

- (void)sceneWillEnterForeground:(UIScene *)scene {
    (void)scene;
    BO1ViewController *vc = [self activeBO1ViewController];
    if (vc) {
        [vc resumeRenderingAndAudioFromBackground];
    }
}

- (void)sceneDidEnterBackground:(UIScene *)scene {
    (void)scene;
    BO1ViewController *vc = [self activeBO1ViewController];
    if (vc) {
        [vc pauseRenderingAndAudioForBackground];
    }
}

@end
#endif
