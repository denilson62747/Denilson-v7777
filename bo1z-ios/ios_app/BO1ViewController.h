#pragma once

#if defined(__APPLE__) && defined(__OBJC__)
#import <UIKit/UIKit.h>
#import <MetalKit/MetalKit.h>
#import <AVFoundation/AVFoundation.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"
#include "bo1_ios_import.h"

@interface BO1ViewController : UIViewController <MTKViewDelegate, UIDocumentPickerDelegate>

@property (nonatomic, strong) MTKView *metalView;
@property (nonatomic, strong) id<MTLDevice> device;
@property (nonatomic, strong) id<MTLCommandQueue> commandQueue;
@property (nonatomic, strong) id<MTLRenderPipelineState> pipelineState;

- (void)handleTouchControls:(CGPoint)location isDown:(BOOL)isDown isRightSide:(BOOL)isRightSide;
- (void)onImportFastFilePressed;
- (void)pauseRenderingAndAudioForBackground;
- (void)resumeRenderingAndAudioFromBackground;
- (void)handleLowMemoryWarning;

@end
#else
// Declaração neutra para compilação cruzada em ambientes não-Apple
#ifdef __cplusplus
extern "C" {
#endif
void BO1_iOS_App_Simulate(void);
#ifdef __cplusplus
}
#endif
#endif
