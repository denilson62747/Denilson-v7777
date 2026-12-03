#if defined(__APPLE__) && defined(__OBJC__)
#import "BO1ViewController.h"
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "bo1_diagnostics.h"
#include <string.h>
#include <math.h>

@interface BO1ViewController ()
@property (nonatomic, strong) id<MTLDepthStencilState> depthStencilState;
@property (nonatomic, strong) id<MTLBuffer> vertexBuffer;
@property (nonatomic, strong) id<MTLBuffer> indexBuffer;
@property (nonatomic, strong) id<MTLSamplerState> textureSampler;
@property (nonatomic, strong) NSMutableArray<id<MTLTexture>> *gpuTextures;
@property (nonatomic, assign) uint32_t syncedTextureGen;

// Áudio espacial procedural via AVAudioEngine
@property (nonatomic, strong) AVAudioEngine *audioEngine;
@property (nonatomic, strong) NSMutableArray<AVAudioPlayerNode *> *audioNodes;
@property (nonatomic, strong) AVAudioFormat *sfxFormat;
@property (nonatomic, assign) NSUInteger nextAudioNodeIdx;

// HUD e controles de toque completos
@property (nonatomic, strong) UILabel *hudLabel;
@property (nonatomic, strong) UILabel *importStatusLabel;
@property (nonatomic, strong) UILabel *crosshairLabel;
@property (nonatomic, strong) UILabel *hitmarkerLabel;
@property (nonatomic, strong) UIView *damageOverlay;
@property (nonatomic, strong) UIButton *useButton;
@property (nonatomic, strong) UIButton *pauseButton;
@property (nonatomic, strong) UIButton *diagButton;
@property (nonatomic, strong) UIButton *restartButton;

// Painel de Diagnostico FastFile (.ff)
@property (nonatomic, strong) UIView *fastFilePanel;
@property (nonatomic, strong) UILabel *fastFileBadgeLabel;
@property (nonatomic, strong) UITextView *fastFileDetailsView;
@property (nonatomic, assign) BO1ImportedFileInfo lastFastFileInfo;
@property (nonatomic, assign) BOOL hasFastFileDiagnostic;

@property (nonatomic, assign) CFTimeInterval lastFrameTime;
@property (nonatomic, assign) int32_t touchYawAccum;
@property (nonatomic, assign) int32_t touchPitchAccum;
@property (nonatomic, assign) int8_t touchForward;
@property (nonatomic, assign) int8_t touchRight;
@property (nonatomic, assign) uint32_t touchButtons;
@property (nonatomic, assign) CGPoint leftTouchOrigin;
@property (nonatomic, assign) CGPoint rightTouchLast;
@property (nonatomic, weak) UITouch *leftTouch;
@property (nonatomic, weak) UITouch *rightTouch;
@end

@implementation BO1ViewController

- (void)viewDidLoad {
    [super viewDidLoad];

    self.device = MTLCreateSystemDefaultDevice();
    NSAssert(self.device != nil, @"Metal nao suportado neste dispositivo.");

    self.metalView = [[MTKView alloc] initWithFrame:self.view.bounds device:self.device];
    self.metalView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.metalView.clearColor = MTLClearColorMake(0.06, 0.08, 0.11, 1.0);
    self.metalView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    self.metalView.depthStencilPixelFormat = MTLPixelFormatDepth32Float;
    self.metalView.preferredFramesPerSecond = 120; // ProMotion iPhone 14 Pro
    self.metalView.delegate = self;
    self.metalView.multipleTouchEnabled = YES;
    [self.view addSubview:self.metalView];

    self.gpuTextures = [NSMutableArray array];
    self.commandQueue = [self.device newCommandQueue];
    [self buildMetalPipeline];
    [self setupSpatialAudioEngine];
    [self buildOverlayHUD];

    // Inicializar Motor BO1 (Arena de 128 MB) e Renderizador Metal uma unica vez
    BO1EngineStatus engStat = BO1_Engine_GetStatus();
    if (engStat.state == BO1_STATE_UNINITIALIZED || engStat.state == BO1_STATE_SHUTDOWN) {
        BO1_Engine_Init(128);
    }

    CGSize drawable = self.metalView.drawableSize;
    int initW = drawable.width > 1.0 ? (int)drawable.width : 2556;
    int initH = drawable.height > 1.0 ? (int)drawable.height : 1179;
    if (!MetalRenderer_GetStats().initialized) {
        MetalRenderer_Init(initW, initH);
    } else {
        MetalRenderer_SetViewport(initW, initH);
    }

    // Configurar diretório Documents/zone/ para importação legal de FastFiles pelo iOS Files
    NSArray *docsPaths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    NSString *docsDir = [docsPaths firstObject];
    Import_SetDocumentsDirectory([docsDir UTF8String]);

    engStat = BO1_Engine_GetStatus();
    if (engStat.state != BO1_STATE_IN_GAME) {
        BO1ImportedFileInfo foundZones[MAX_IMPORTED_ZONES];
        uint32_t zoneCount = Import_ScanZoneDirectory(foundZones, MAX_IMPORTED_ZONES);
        int loadedFromUserFile = 0;

        for (uint32_t i = 0; i < zoneCount; i++) {
            self.lastFastFileInfo = foundZones[i];
            self.hasFastFileDiagnostic = YES;
            if (foundZones[i].valid_header) {
                if (BO1_Engine_LoadZoneFromFile(foundZones[i].filename, foundZones[i].filepath)) {
                    FastFileStatus ffStat;
                    DB_GetLastFastFileStatus(&ffStat);
                    Import_ApplyLoadOutcome(&foundZones[i], 1, &ffStat, "Zona carregada de Documents/zone/");
                    self.lastFastFileInfo = foundZones[i];
                    loadedFromUserFile = 1;
                    self.importStatusLabel.text = [NSString stringWithFormat:@"Zone: %s (%u/%u assets)",
                                                   foundZones[i].filename,
                                                   foundZones[i].loaded_asset_count,
                                                   foundZones[i].asset_count];
                    break;
                } else {
                    FastFileStatus ffStat;
                    DB_GetLastFastFileStatus(&ffStat);
                    Import_ApplyLoadOutcome(&foundZones[i], 0, &ffStat,
                                            "Cabecalho valido, mas assets insuficientes ou nao decodificaveis (nao carregado).");
                    self.lastFastFileInfo = foundZones[i];
                }
            }
        }

        if (!loadedFromUserFile) {
            BO1_Engine_StartIndependentSession("bunker51_independent");
            if (self.hasFastFileDiagnostic) {
                self.importStatusLabel.text = [NSString stringWithFormat:@".ff nao carregado: %s (%s)",
                                               self.lastFastFileInfo.filename,
                                               self.lastFastFileInfo.validation_label];
            } else {
                self.importStatusLabel.text = @"Sessao Independente (Importar .ff ou abrir Diag .ff)";
            }
        }
    }
    [self refreshFastFileDiagnosticPanel];

    // Registrar observadores de audio, memoria e estado termico do iOS (Fase 10)
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    [nc addObserver:self
           selector:@selector(handleLowMemoryWarning)
               name:UIApplicationDidReceiveMemoryWarningNotification
             object:nil];
    [nc addObserver:self
           selector:@selector(handleAudioSessionInterruption:)
               name:AVAudioSessionInterruptionNotification
             object:nil];
    [nc addObserver:self
           selector:@selector(handleAudioRouteChange:)
               name:AVAudioSessionRouteChangeNotification
             object:nil];
    [nc addObserver:self
           selector:@selector(updateThermalTelemetry)
               name:NSProcessInfoThermalStateDidChangeNotification
             object:nil];
    [nc addObserver:self
           selector:@selector(handleAudioEngineConfigurationChange:)
               name:AVAudioEngineConfigurationChangeNotification
             object:self.audioEngine];

    [self updateThermalTelemetry];
    [self syncRegisteredMetalTextures];
    self.lastFrameTime = CACurrentMediaTime();
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    if (self.metalView) {
        self.metalView.frame = self.view.bounds;
    }
    if (self.damageOverlay) {
        self.damageOverlay.frame = self.view.bounds;
    }
    if (self.fastFilePanel) {
        CGFloat panelW = fmin(560.0, self.view.bounds.size.width - 36.0);
        CGFloat panelH = fmin(336.0, self.view.bounds.size.height - 32.0);
        self.fastFilePanel.frame = CGRectMake((self.view.bounds.size.width - panelW) * 0.5,
                                              (self.view.bounds.size.height - panelH) * 0.5,
                                              panelW, panelH);
    }
}

- (void)setupSpatialAudioEngine {
    AVAudioSession *session = [AVAudioSession sharedInstance];
    NSError *sessionErr = nil;
    [session setCategory:AVAudioSessionCategoryPlayback
                    mode:AVAudioSessionModeDefault
                 options:AVAudioSessionCategoryOptionMixWithOthers
                   error:&sessionErr];
    [session setActive:YES error:&sessionErr];
    if (sessionErr) {
        NSLog(@"[BO1 AUDIO] Aviso ao configurar AVAudioSession: %@", sessionErr);
    }

    self.audioEngine = [[AVAudioEngine alloc] init];
    self.audioNodes = [NSMutableArray arrayWithCapacity:6];
    self.sfxFormat = [[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
                                                      sampleRate:(double)BO1_SFX_SAMPLE_RATE
                                                        channels:1
                                                     interleaved:NO];
    AVAudioMixerNode *mixer = [self.audioEngine mainMixerNode];
    for (int i = 0; i < 6; i++) {
        AVAudioPlayerNode *node = [[AVAudioPlayerNode alloc] init];
        [self.audioEngine attachNode:node];
        [self.audioEngine connect:node to:mixer format:self.sfxFormat];
        [self.audioNodes addObject:node];
    }

    NSError *audioErr = nil;
    if ([self.audioEngine startAndReturnError:&audioErr]) {
        for (AVAudioPlayerNode *node in self.audioNodes) {
            [node play];
        }
    } else {
        NSLog(@"[BO1 AUDIO] Falha ao iniciar AVAudioEngine: %@", audioErr);
    }
}

- (void)drainSpatialAudioEvents {
    if (!self.audioEngine.running || !self.sfxFormat || [self.audioNodes count] == 0) {
        BO1AudioEvent discard;
        while (AudioVFX_PollAudioEvent(&discard)) {}
        return;
    }

    BO1AudioEvent evt;
    while (AudioVFX_PollAudioEvent(&evt)) {
        uint32_t sampleCount = 0;
        const int16_t *pcm16 = AudioVFX_GetSoundPCM(evt.sound_id, &sampleCount);
        if (!pcm16 || sampleCount == 0) continue;

        AVAudioPCMBuffer *buf = [[AVAudioPCMBuffer alloc] initWithPCMFormat:self.sfxFormat
                                                              frameCapacity:(AVAudioFrameCount)sampleCount];
        if (!buf) continue;
        buf.frameLength = (AVAudioFrameCount)sampleCount;
        float *dst = buf.floatChannelData[0];
        for (uint32_t i = 0; i < sampleCount; i++) {
            dst[i] = (float)pcm16[i] / 32768.0f;
        }

        AVAudioPlayerNode *node = self.audioNodes[self.nextAudioNodeIdx % [self.audioNodes count]];
        self.nextAudioNodeIdx++;
        node.volume = fmaxf(0.05f, fminf(1.0f, evt.gain));
        node.pan = fmaxf(-1.0f, fminf(1.0f, evt.pan));
        if (!node.isPlaying) {
            [node play];
        }
        [node scheduleBuffer:buf completionHandler:nil];
    }
}

- (void)buildMetalPipeline {
    const char *mslCStr = MetalRenderer_GetMSLSource();
    NSString *mslSource = [NSString stringWithUTF8String:mslCStr];
    NSError *error = nil;
    id<MTLLibrary> library = [self.device newLibraryWithSource:mslSource options:nil error:&error];
    if (!library) {
        NSLog(@"[BO1 METAL] Erro ao compilar shaders MSL: %@", error);
        return;
    }

    id<MTLFunction> vertFunc = [library newFunctionWithName:@"bo1_vertex_main"];
    id<MTLFunction> fragFunc = [library newFunctionWithName:@"bo1_fragment_textured"];
    if (!fragFunc) {
        fragFunc = [library newFunctionWithName:@"bo1_fragment_main"];
    }

    MTLVertexDescriptor *vdesc = [[MTLVertexDescriptor alloc] init];
    vdesc.attributes[0].format = MTLVertexFormatFloat3;
    vdesc.attributes[0].offset = offsetof(MetalVertex3D, position);
    vdesc.attributes[0].bufferIndex = 0;

    vdesc.attributes[1].format = MTLVertexFormatFloat3;
    vdesc.attributes[1].offset = offsetof(MetalVertex3D, normal);
    vdesc.attributes[1].bufferIndex = 0;

    vdesc.attributes[2].format = MTLVertexFormatFloat2;
    vdesc.attributes[2].offset = offsetof(MetalVertex3D, uv);
    vdesc.attributes[2].bufferIndex = 0;

    vdesc.attributes[3].format = MTLVertexFormatUChar4;
    vdesc.attributes[3].offset = offsetof(MetalVertex3D, color);
    vdesc.attributes[3].bufferIndex = 0;

    vdesc.layouts[0].stride = sizeof(MetalVertex3D);
    vdesc.layouts[0].stepRate = 1;
    vdesc.layouts[0].stepFunction = MTLVertexStepFunctionPerVertex;

    MTLRenderPipelineDescriptor *pdesc = [[MTLRenderPipelineDescriptor alloc] init];
    pdesc.vertexFunction = vertFunc;
    pdesc.fragmentFunction = fragFunc;
    pdesc.vertexDescriptor = vdesc;
    pdesc.colorAttachments[0].pixelFormat = self.metalView.colorPixelFormat;
    pdesc.depthAttachmentPixelFormat = self.metalView.depthStencilPixelFormat;

    self.pipelineState = [self.device newRenderPipelineStateWithDescriptor:pdesc error:&error];
    if (!self.pipelineState) {
        NSLog(@"[BO1 METAL] Erro ao criar MTLRenderPipelineState: %@", error);
    }

    MTLDepthStencilDescriptor *ddesc = [[MTLDepthStencilDescriptor alloc] init];
    ddesc.depthCompareFunction = MTLCompareFunctionLess;
    ddesc.depthWriteEnabled = YES;
    self.depthStencilState = [self.device newDepthStencilStateWithDescriptor:ddesc];

    MTLSamplerDescriptor *sdesc = [[MTLSamplerDescriptor alloc] init];
    sdesc.minFilter = MTLSamplerMinMagFilterLinear;
    sdesc.magFilter = MTLSamplerMinMagFilterLinear;
    sdesc.sAddressMode = MTLSamplerAddressModeRepeat;
    sdesc.tAddressMode = MTLSamplerAddressModeRepeat;
    self.textureSampler = [self.device newSamplerStateWithDescriptor:sdesc];

    self.vertexBuffer = [self.device newBufferWithLength:32768 * sizeof(MetalVertex3D)
                                                 options:MTLResourceStorageModeShared];
    self.indexBuffer = [self.device newBufferWithLength:65536 * sizeof(uint16_t)
                                                options:MTLResourceStorageModeShared];
}

- (void)syncRegisteredMetalTextures {
    [self.gpuTextures removeAllObjects];
    uint32_t texCount = MetalRenderer_GetTextureCount();
    for (uint32_t i = 0; i < texCount; i++) {
        const MetalTextureRecord *rec = MetalRenderer_GetTextureRecord((int32_t)i);
        if (!rec || !rec->active || !rec->rgba_pixels || rec->width == 0 || rec->height == 0) {
            continue;
        }
        MTLTextureDescriptor *tdesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                         width:rec->width
                                                                                        height:rec->height
                                                                                     mipmapped:NO];
        tdesc.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [self.device newTextureWithDescriptor:tdesc];
        if (tex) {
            MTLRegion region = MTLRegionMake2D(0, 0, rec->width, rec->height);
            [tex replaceRegion:region
                   mipmapLevel:0
                     withBytes:rec->rgba_pixels
                   bytesPerRow:rec->width * 4];
            [self.gpuTextures addObject:tex];
        }
    }
    self.syncedTextureGen = MetalRenderer_GetTextureGeneration();
}

- (void)buildOverlayHUD {
    CGFloat w = self.view.bounds.size.width;
    CGFloat h = self.view.bounds.size.height;

    self.damageOverlay = [[UIView alloc] initWithFrame:self.view.bounds];
    self.damageOverlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.damageOverlay.backgroundColor = [UIColor colorWithRed:0.85 green:0.05 blue:0.05 alpha:1.0];
    self.damageOverlay.alpha = 0.0;
    self.damageOverlay.userInteractionEnabled = NO;
    [self.view addSubview:self.damageOverlay];

    self.hudLabel = [[UILabel alloc] initWithFrame:CGRectMake(20, 14, w - 350, 48)];
    self.hudLabel.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleBottomMargin;
    self.hudLabel.textColor = [UIColor colorWithRed:0.95 green:0.97 blue:1.0 alpha:0.96];
    self.hudLabel.font = [UIFont monospacedSystemFontOfSize:13.0 weight:UIFontWeightSemibold];
    self.hudLabel.numberOfLines = 2;
    self.hudLabel.text = @"BO1 Zombies iOS | Inicializando...";
    [self.view addSubview:self.hudLabel];

    self.importStatusLabel = [[UILabel alloc] initWithFrame:CGRectMake(20, 64, w - 40, 20)];
    self.importStatusLabel.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleBottomMargin;
    self.importStatusLabel.textColor = [UIColor colorWithRed:0.70 green:0.85 blue:1.0 alpha:0.85];
    self.importStatusLabel.font = [UIFont monospacedSystemFontOfSize:11.0 weight:UIFontWeightRegular];
    self.importStatusLabel.text = @"Assets: Aguardando...";
    [self.view addSubview:self.importStatusLabel];

    self.crosshairLabel = [[UILabel alloc] initWithFrame:CGRectMake((w - 24) * 0.5, (h - 24) * 0.5, 24, 24)];
    self.crosshairLabel.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleRightMargin |
                                           UIViewAutoresizingFlexibleTopMargin | UIViewAutoresizingFlexibleBottomMargin;
    self.crosshairLabel.textAlignment = NSTextAlignmentCenter;
    self.crosshairLabel.textColor = [UIColor colorWithWhite:1.0 alpha:0.85];
    self.crosshairLabel.font = [UIFont systemFontOfSize:18.0 weight:UIFontWeightLight];
    self.crosshairLabel.text = @"+";
    self.crosshairLabel.userInteractionEnabled = NO;
    [self.view addSubview:self.crosshairLabel];

    self.hitmarkerLabel = [[UILabel alloc] initWithFrame:CGRectMake((w - 30) * 0.5, (h - 30) * 0.5, 30, 30)];
    self.hitmarkerLabel.autoresizingMask = self.crosshairLabel.autoresizingMask;
    self.hitmarkerLabel.textAlignment = NSTextAlignmentCenter;
    self.hitmarkerLabel.textColor = [UIColor colorWithRed:1.0 green:0.25 blue:0.25 alpha:1.0];
    self.hitmarkerLabel.font = [UIFont systemFontOfSize:22.0 weight:UIFontWeightBold];
    self.hitmarkerLabel.text = @"x";
    self.hitmarkerLabel.hidden = YES;
    self.hitmarkerLabel.userInteractionEnabled = NO;
    [self.view addSubview:self.hitmarkerLabel];

    UIButton *importBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    importBtn.frame = CGRectMake(w - 134, 16, 114, 34);
    importBtn.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleBottomMargin;
    importBtn.backgroundColor = [UIColor colorWithRed:0.18 green:0.32 blue:0.48 alpha:0.85];
    importBtn.layer.cornerRadius = 9.0;
    [importBtn setTitle:@"Importar .ff" forState:UIControlStateNormal];
    [importBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    importBtn.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightSemibold];
    [importBtn addTarget:self action:@selector(onImportFastFilePressed) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:importBtn];

    self.diagButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.diagButton.frame = CGRectMake(w - 232, 16, 90, 34);
    self.diagButton.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleBottomMargin;
    self.diagButton.backgroundColor = [UIColor colorWithRed:0.16 green:0.45 blue:0.42 alpha:0.85];
    self.diagButton.layer.cornerRadius = 9.0;
    [self.diagButton setTitle:@"Diag .ff" forState:UIControlStateNormal];
    [self.diagButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    self.diagButton.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightSemibold];
    [self.diagButton addTarget:self action:@selector(onToggleFastFileDiagnostics) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:self.diagButton];

    self.pauseButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.pauseButton.frame = CGRectMake(w - 318, 16, 78, 34);
    self.pauseButton.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleBottomMargin;
    self.pauseButton.backgroundColor = [UIColor colorWithRed:0.25 green:0.28 blue:0.34 alpha:0.85];
    self.pauseButton.layer.cornerRadius = 9.0;
    [self.pauseButton setTitle:@"PAUSE" forState:UIControlStateNormal];
    [self.pauseButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    self.pauseButton.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightSemibold];
    [self.pauseButton addTarget:self action:@selector(onPausePressed) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:self.pauseButton];

    self.restartButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.restartButton.frame = CGRectMake((w - 170) * 0.5, h * 0.58, 170, 44);
    self.restartButton.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleRightMargin |
                                          UIViewAutoresizingFlexibleTopMargin | UIViewAutoresizingFlexibleBottomMargin;
    self.restartButton.backgroundColor = [UIColor colorWithRed:0.75 green:0.16 blue:0.16 alpha:0.92];
    self.restartButton.layer.cornerRadius = 10.0;
    [self.restartButton setTitle:@"REINICIAR" forState:UIControlStateNormal];
    [self.restartButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    self.restartButton.titleLabel.font = [UIFont systemFontOfSize:14.0 weight:UIFontWeightBold];
    [self.restartButton addTarget:self action:@selector(onRestartPressed) forControlEvents:UIControlEventTouchUpInside];
    self.restartButton.hidden = YES;
    [self.view addSubview:self.restartButton];

    UIButton *fireBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    fireBtn.frame = CGRectMake(w - 104, h - 108, 76, 76);
    fireBtn.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
    fireBtn.backgroundColor = [UIColor colorWithRed:0.85 green:0.20 blue:0.20 alpha:0.70];
    fireBtn.layer.cornerRadius = 38.0;
    [fireBtn setTitle:@"FIRE" forState:UIControlStateNormal];
    [fireBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    [fireBtn addTarget:self action:@selector(onFireDown) forControlEvents:UIControlEventTouchDown];
    [fireBtn addTarget:self action:@selector(onFireUp) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel];
    [self.view addSubview:fireBtn];

    UIButton *reloadBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    reloadBtn.frame = CGRectMake(w - 104, h - 172, 76, 48);
    reloadBtn.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
    reloadBtn.backgroundColor = [UIColor colorWithRed:0.20 green:0.42 blue:0.65 alpha:0.75];
    reloadBtn.layer.cornerRadius = 12.0;
    [reloadBtn setTitle:@"RELOAD" forState:UIControlStateNormal];
    [reloadBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    reloadBtn.titleLabel.font = [UIFont systemFontOfSize:11.0 weight:UIFontWeightBold];
    [reloadBtn addTarget:self action:@selector(onReloadPressed) forControlEvents:UIControlEventTouchDown];
    [self.view addSubview:reloadBtn];

    UIButton *swapBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    swapBtn.frame = CGRectMake(w - 190, h - 172, 74, 48);
    swapBtn.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
    swapBtn.backgroundColor = [UIColor colorWithRed:0.35 green:0.35 blue:0.45 alpha:0.75];
    swapBtn.layer.cornerRadius = 12.0;
    [swapBtn setTitle:@"ARMA" forState:UIControlStateNormal];
    [swapBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    swapBtn.titleLabel.font = [UIFont systemFontOfSize:11.0 weight:UIFontWeightBold];
    [swapBtn addTarget:self action:@selector(onSwapPressed) forControlEvents:UIControlEventTouchDown];
    [self.view addSubview:swapBtn];

    self.useButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.useButton.frame = CGRectMake(w - 224, h - 98, 108, 48);
    self.useButton.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
    self.useButton.backgroundColor = [UIColor colorWithRed:0.15 green:0.55 blue:0.85 alpha:0.75];
    self.useButton.layer.cornerRadius = 12.0;
    [self.useButton setTitle:@"USE" forState:UIControlStateNormal];
    [self.useButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    self.useButton.titleLabel.font = [UIFont systemFontOfSize:11.0 weight:UIFontWeightSemibold];
    [self.useButton addTarget:self action:@selector(onUsePressed) forControlEvents:UIControlEventTouchDown];
    [self.view addSubview:self.useButton];

    [self buildFastFileDiagnosticPanel];
}

- (void)buildFastFileDiagnosticPanel {
    CGFloat w = self.view.bounds.size.width;
    CGFloat h = self.view.bounds.size.height;
    CGFloat panelW = fmin(560.0, w - 36.0);
    CGFloat panelH = fmin(336.0, h - 32.0);

    self.fastFilePanel = [[UIView alloc] initWithFrame:CGRectMake((w - panelW) * 0.5, (h - panelH) * 0.5, panelW, panelH)];
    self.fastFilePanel.backgroundColor = [UIColor colorWithRed:0.06 green:0.08 blue:0.12 alpha:0.95];
    self.fastFilePanel.layer.cornerRadius = 14.0;
    self.fastFilePanel.layer.borderWidth = 1.2;
    self.fastFilePanel.layer.borderColor = [UIColor colorWithRed:0.28 green:0.56 blue:0.82 alpha:0.85].CGColor;
    self.fastFilePanel.hidden = YES;
    [self.view addSubview:self.fastFilePanel];

    UILabel *titleLbl = [[UILabel alloc] initWithFrame:CGRectMake(16, 12, panelW - 220, 24)];
    titleLbl.text = @"Diagnostico FastFile (.ff)";
    titleLbl.textColor = [UIColor whiteColor];
    titleLbl.font = [UIFont systemFontOfSize:15.0 weight:UIFontWeightBold];
    [self.fastFilePanel addSubview:titleLbl];

    self.fastFileBadgeLabel = [[UILabel alloc] initWithFrame:CGRectMake(panelW - 208, 12, 192, 24)];
    self.fastFileBadgeLabel.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin;
    self.fastFileBadgeLabel.textAlignment = NSTextAlignmentCenter;
    self.fastFileBadgeLabel.layer.cornerRadius = 6.0;
    self.fastFileBadgeLabel.layer.masksToBounds = YES;
    self.fastFileBadgeLabel.font = [UIFont monospacedSystemFontOfSize:10.5 weight:UIFontWeightBold];
    self.fastFileBadgeLabel.textColor = [UIColor whiteColor];
    self.fastFileBadgeLabel.backgroundColor = [UIColor colorWithWhite:0.28 alpha:1.0];
    self.fastFileBadgeLabel.text = @"SEM ARQUIVO .FF";
    [self.fastFilePanel addSubview:self.fastFileBadgeLabel];

    self.fastFileDetailsView = [[UITextView alloc] initWithFrame:CGRectMake(14, 44, panelW - 28, panelH - 102)];
    self.fastFileDetailsView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.fastFileDetailsView.backgroundColor = [UIColor colorWithRed:0.03 green:0.05 blue:0.08 alpha:0.92];
    self.fastFileDetailsView.textColor = [UIColor colorWithRed:0.88 green:0.93 blue:0.98 alpha:1.0];
    self.fastFileDetailsView.font = [UIFont monospacedSystemFontOfSize:11.5 weight:UIFontWeightRegular];
    self.fastFileDetailsView.editable = NO;
    self.fastFileDetailsView.selectable = YES;
    self.fastFileDetailsView.layer.cornerRadius = 8.0;
    self.fastFileDetailsView.textContainerInset = UIEdgeInsetsMake(8, 8, 8, 8);
    [self.fastFilePanel addSubview:self.fastFileDetailsView];

    UIButton *pickBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    pickBtn.frame = CGRectMake(16, panelH - 48, 148, 36);
    pickBtn.autoresizingMask = UIViewAutoresizingFlexibleTopMargin;
    pickBtn.backgroundColor = [UIColor colorWithRed:0.18 green:0.42 blue:0.68 alpha:0.95];
    pickBtn.layer.cornerRadius = 8.0;
    [pickBtn setTitle:@"Selecionar .ff" forState:UIControlStateNormal];
    [pickBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    pickBtn.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightSemibold];
    [pickBtn addTarget:self action:@selector(onImportFastFilePressed) forControlEvents:UIControlEventTouchUpInside];
    [self.fastFilePanel addSubview:pickBtn];

    UIButton *rescanBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    rescanBtn.frame = CGRectMake(174, panelH - 48, 152, 36);
    rescanBtn.autoresizingMask = UIViewAutoresizingFlexibleTopMargin;
    rescanBtn.backgroundColor = [UIColor colorWithRed:0.20 green:0.35 blue:0.40 alpha:0.95];
    rescanBtn.layer.cornerRadius = 8.0;
    [rescanBtn setTitle:@"Reescanear zone/" forState:UIControlStateNormal];
    [rescanBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    rescanBtn.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightSemibold];
    [rescanBtn addTarget:self action:@selector(onRescanZonesPressed) forControlEvents:UIControlEventTouchUpInside];
    [self.fastFilePanel addSubview:rescanBtn];

    UIButton *closeBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    closeBtn.frame = CGRectMake(panelW - 112, panelH - 48, 96, 36);
    closeBtn.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
    closeBtn.backgroundColor = [UIColor colorWithRed:0.42 green:0.22 blue:0.24 alpha:0.95];
    closeBtn.layer.cornerRadius = 8.0;
    [closeBtn setTitle:@"Fechar" forState:UIControlStateNormal];
    [closeBtn setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    closeBtn.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightBold];
    [closeBtn addTarget:self action:@selector(onCloseFastFileDiagnostics) forControlEvents:UIControlEventTouchUpInside];
    [self.fastFilePanel addSubview:closeBtn];
}

- (void)refreshFastFileDiagnosticPanel {
    if (!self.fastFileDetailsView || !self.fastFileBadgeLabel) return;

    if (!self.hasFastFileDiagnostic) {
        BO1EngineStatus est = BO1_Engine_GetStatus();
        self.fastFileBadgeLabel.backgroundColor = [UIColor colorWithRed:0.26 green:0.32 blue:0.40 alpha:1.0];
        self.fastFileBadgeLabel.text = @"NENHUM .FF IMPORTADO";
        self.fastFileDetailsView.text = [NSString stringWithFormat:
            @"Arquivo        : Nenhum .ff selecionado em Documents/zone/\n"
            @"Magic          : N/A (sessao independente: %s)\n"
            @"Versao         : N/A\n"
            @"Protecao       : Sem arquivo externo\n"
            @"Descompactacao : N/A\n"
            @"Assets         : Motor ativo com %u assets internos\n"
            @"Validacao      : Aguardando arquivo .ff (IWff / TAff)\n\n"
            @"Nota: Reconhecimento de cabecalho nao marca o arquivo como carregado.",
            est.current_zone, est.active_assets_count];
        return;
    }

    const BO1ImportedFileInfo &info = self.lastFastFileInfo;
    if (info.loaded_into_engine) {
        self.fastFileBadgeLabel.backgroundColor = [UIColor colorWithRed:0.14 green:0.55 blue:0.28 alpha:1.0];
    } else if (info.valid_header) {
        self.fastFileBadgeLabel.backgroundColor = [UIColor colorWithRed:0.72 green:0.48 blue:0.10 alpha:1.0];
    } else {
        self.fastFileBadgeLabel.backgroundColor = [UIColor colorWithRed:0.70 green:0.18 blue:0.18 alpha:1.0];
    }
    self.fastFileBadgeLabel.text = [NSString stringWithUTF8String:info.validation_label[0] ? info.validation_label : "DESCONHECIDO"];

    NSString *loadedState = info.loaded_into_engine ? @"SIM (ativos no Hunk e auditados)" : @"NAO (nao carregado para gameplay)";
    NSString *headerState = info.valid_header ? @"RECONHECIDO / VALIDO" : @"REJEITADO";

    self.fastFileDetailsView.text = [NSString stringWithFormat:
        @"Arquivo        : %s (%u bytes)\n"
        @"Magic          : %s (0x%08X)\n"
        @"Versao         : %u\n"
        @"Protecao       : %s\n"
        @"Descompactacao : %s (XFile=%u B)\n"
        @"Assets         : %u carregados no motor | %u declarados | %u strings | %u deps\n"
        @"Validacao      : Cabecalho=%@ | Carga=%@ (cod=%d)\n"
        @"Detalhe        : %s",
        info.filename[0] ? info.filename : "(desconhecido)", info.file_size,
        info.magic_str[0] ? info.magic_str : "N/A", info.magic,
        info.version,
        info.protection_type[0] ? info.protection_type : "Desconhecida",
        info.decompression_status[0] ? info.decompression_status : "N/A", info.xfile_size,
        info.loaded_asset_count, info.asset_count, info.script_string_count, info.depend_count,
        headerState, loadedState, (int)info.validation_status,
        info.status_message[0] ? info.status_message : "-"];
}

- (void)onToggleFastFileDiagnostics {
    [self refreshFastFileDiagnosticPanel];
    self.fastFilePanel.hidden = !self.fastFilePanel.hidden;
}

- (void)onCloseFastFileDiagnostics {
    self.fastFilePanel.hidden = YES;
}

- (void)onRescanZonesPressed {
    BO1ImportedFileInfo foundZones[MAX_IMPORTED_ZONES];
    uint32_t zoneCount = Import_ScanZoneDirectory(foundZones, MAX_IMPORTED_ZONES);
    if (zoneCount == 0) {
        self.hasFastFileDiagnostic = NO;
        [self refreshFastFileDiagnosticPanel];
        return;
    }

    BO1ImportedFileInfo chosen = foundZones[0];
    for (uint32_t i = 0; i < zoneCount; i++) {
        chosen = foundZones[i];
        if (chosen.valid_header) {
            if (BO1_Engine_LoadZoneFromFile(chosen.filename, chosen.filepath)) {
                FastFileStatus ffStat;
                DB_GetLastFastFileStatus(&ffStat);
                Import_ApplyLoadOutcome(&chosen, 1, &ffStat, "Zona carregada de Documents/zone/");
                [self syncRegisteredMetalTextures];
                break;
            } else {
                FastFileStatus ffStat;
                DB_GetLastFastFileStatus(&ffStat);
                Import_ApplyLoadOutcome(&chosen, 0, &ffStat, nullptr);
                BO1_Engine_StartIndependentSession("bunker51_independent");
                [self syncRegisteredMetalTextures];
            }
        }
    }
    self.lastFastFileInfo = chosen;
    self.hasFastFileDiagnostic = YES;
    self.importStatusLabel.text = [NSString stringWithFormat:@"Diag .ff: %s (%s)",
                                   chosen.filename, chosen.validation_label];
    [self refreshFastFileDiagnosticPanel];
}

- (void)onImportFastFilePressed {
    NSArray<UTType *> *types = @[UTTypeData, UTTypeItem];
    UIDocumentPickerViewController *picker =
        [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types asCopy:YES];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    NSURL *pickedURL = [urls firstObject];
    if (!pickedURL) return;

    NSString *filename = [pickedURL lastPathComponent];
    BO1ImportedFileInfo info;
    if (Import_CopyLegitimateFastFile([pickedURL.path UTF8String], [filename UTF8String], &info)) {
        if (BO1_Engine_LoadZoneFromFile(info.filename, info.filepath)) {
            FastFileStatus ffStat;
            DB_GetLastFastFileStatus(&ffStat);
            Import_ApplyLoadOutcome(&info, 1, &ffStat, "Importado, descompactado e carregado no motor.");
            [self syncRegisteredMetalTextures];
            self.importStatusLabel.text = [NSString stringWithFormat:@"Carregado: %s (%u/%u assets)",
                                           info.filename, info.loaded_asset_count, info.asset_count];
        } else {
            FastFileStatus ffStat;
            DB_GetLastFastFileStatus(&ffStat);
            BO1AssetAuditReport audit = BO1_Engine_GetLastAssetReport();
            char reason[160];
            if (ffStat.asset_count == 0) {
                snprintf(reason, sizeof(reason),
                         "Cabecalho %s v%u reconhecido (%u declarados), mas 0 assets decodificaveis: nao carregado.",
                         info.magic_str, info.version, info.asset_count);
            } else {
                snprintf(reason, sizeof(reason),
                         "Cabecalho %s v%u valido (%u assets), mas faltam %u obrigatorios (%u/%u): nao carregado.",
                         info.magic_str, info.version, info.asset_count,
                         audit.missing_required_count, audit.resolved_count, audit.total_dependencies);
            }
            Import_ApplyLoadOutcome(&info, 0, &ffStat, reason);
            BO1_Engine_StartIndependentSession("bunker51_independent");
            [self syncRegisteredMetalTextures];
            self.importStatusLabel.text = [NSString stringWithFormat:@"Nao carregado: %s (ver Diag .ff)", info.filename];
        }
    } else {
        // Cabecalho rejeitado (ex.: IWff0100 cifrado/assinado ou versao/endianness invalida)
        Import_ApplyLoadOutcome(&info, 0, nullptr, nullptr);
        self.importStatusLabel.text = [NSString stringWithFormat:@"Rejeitado: %s (%s)",
                                       info.filename, info.validation_label];
    }

    self.lastFastFileInfo = info;
    self.hasFastFileDiagnostic = YES;
    [self refreshFastFileDiagnosticPanel];
    self.fastFilePanel.hidden = NO;
}

- (void)onFireDown    { self.touchButtons |= BTN_ATTACK; }
- (void)onFireUp      { self.touchButtons &= ~BTN_ATTACK; }
- (void)onReloadPressed { PW_StartReload(); }
- (void)onSwapPressed {
    BO1PlayerHUDState hud = PW_GetHUDState();
    PW_SwitchWeapon((hud.active_slot + 1) % PW_MAX_WEAPONS);
}
- (void)onUsePressed  { PW_TryInteractNearest(); }
- (void)onPausePressed {
    BO1GameSessionState gs = GS_GetSession();
    if (gs.current_state == GS_PAUSED) {
        BO1_Engine_Resume();
    } else if (gs.current_state == GS_PLAYING || gs.current_state == GS_ROUND_INTERMISSION) {
        BO1_Engine_Pause();
    }
}
- (void)onRestartPressed {
    BO1_Engine_RestartMatch();
    [self syncRegisteredMetalTextures];
}

- (void)handleTouchControls:(CGPoint)location isDown:(BOOL)isDown isRightSide:(BOOL)isRightSide {
    if (!isDown) {
        self.touchForward = 0;
        self.touchRight = 0;
        return;
    }
    if (!isRightSide) {
        self.touchForward = 127;
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    if (self.fastFilePanel && !self.fastFilePanel.hidden) return;
    CGFloat halfW = self.view.bounds.size.width * 0.5;
    for (UITouch *t in touches) {
        CGPoint p = [t locationInView:self.view];
        if (p.x < halfW && self.leftTouch == nil) {
            self.leftTouch = t;
            self.leftTouchOrigin = p;
        } else if (p.x >= halfW && self.rightTouch == nil) {
            self.rightTouch = t;
            self.rightTouchLast = p;
        }
    }
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        CGPoint p = [t locationInView:self.view];
        if (t == self.leftTouch) {
            CGFloat dx = p.x - self.leftTouchOrigin.x;
            CGFloat dy = self.leftTouchOrigin.y - p.y;
            self.touchRight = (int8_t)fmax(-127.0, fmin(127.0, dx * 2.0));
            self.touchForward = (int8_t)fmax(-127.0, fmin(127.0, dy * 2.0));
        } else if (t == self.rightTouch) {
            CGFloat dx = p.x - self.rightTouchLast.x;
            CGFloat dy = p.y - self.rightTouchLast.y;
            self.touchYawAccum -= (int32_t)(dx * 48.0);
            self.touchPitchAccum += (int32_t)(dy * 32.0);
            if (self.touchPitchAccum > 14563) self.touchPitchAccum = 14563;
            if (self.touchPitchAccum < -14563) self.touchPitchAccum = -14563;
            self.rightTouchLast = p;
        }
    }
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        if (t == self.leftTouch) {
            self.leftTouch = nil;
            self.touchForward = 0;
            self.touchRight = 0;
        } else if (t == self.rightTouch) {
            self.rightTouch = nil;
        }
    }
}

- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
    MetalRenderer_SetViewport((int)size.width, (int)size.height);
}

- (void)drawInMTKView:(MTKView *)view {
    CFTimeInterval now = CACurrentMediaTime();
    float dt = (float)(now - self.lastFrameTime);
    if (dt <= 0.0f || dt > 0.1f) dt = 1.0f / 60.0f;
    self.lastFrameTime = now;

    usercmd_s cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.serverTime = (int32_t)fmod(now * 1000.0, 2000000000.0);
    cmd.forwardmove = self.touchForward;
    cmd.rightmove = self.touchRight;
    cmd.angles[0] = self.touchPitchAccum;
    cmd.angles[1] = self.touchYawAccum;
    cmd.buttons = self.touchButtons;
    BO1_Engine_HandleInput(&cmd);

    BO1_Engine_Frame(dt);
    [self drainSpatialAudioEvents];

    MetalRenderer_BeginFrame();
    MetalRenderScene_SubmitWorld();

    if (self.syncedTextureGen != MetalRenderer_GetTextureGeneration() ||
        [self.gpuTextures count] != MetalRenderer_GetTextureCount()) {
        [self syncRegisteredMetalTextures];
    }

    uint32_t vcount = 0, icount = 0;
    const MetalVertex3D *verts = MetalRenderer_GetStagingVertices(&vcount);
    const uint16_t *indices = MetalRenderer_GetStagingIndices(&icount);

    id<MTLCommandBuffer> cmdBuf = [self.commandQueue commandBuffer];
    MTLRenderPassDescriptor *rpd = view.currentRenderPassDescriptor;
    if (rpd && self.pipelineState && vcount > 0 && icount > 0) {
        uint32_t safeVCount = vcount > 32768 ? 32768 : vcount;
        uint32_t safeICount = icount > 65536 ? 65536 : icount;
        memcpy([self.vertexBuffer contents], verts, safeVCount * sizeof(MetalVertex3D));
        memcpy([self.indexBuffer contents], indices, safeICount * sizeof(uint16_t));

        MetalUniforms baseUniforms;
        MetalRenderer_BuildUniformsForPlayer(&baseUniforms);

        id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
        [enc setRenderPipelineState:self.pipelineState];
        [enc setDepthStencilState:self.depthStencilState];
        [enc setVertexBuffer:self.vertexBuffer offset:0 atIndex:0];
        if (self.textureSampler) {
            [enc setFragmentSamplerState:self.textureSampler atIndex:0];
        }

        uint32_t batchCount = 0;
        const MetalDrawBatch *batches = MetalRenderer_GetDrawBatches(&batchCount);
        if (batches && batchCount > 0) {
            for (uint32_t b = 0; b < batchCount; b++) {
                const MetalDrawBatch &batch = batches[b];
                if (batch.index_offset >= safeICount || batch.index_count == 0) continue;
                uint32_t drawCount = batch.index_count;
                if (batch.index_offset + drawCount > safeICount) {
                    drawCount = safeICount - batch.index_offset;
                }
                MetalUniforms batchUniforms;
                MetalRenderer_BuildUniformsForBatch(&baseUniforms, &batch, &batchUniforms);
                [enc setVertexBytes:&batchUniforms length:sizeof(batchUniforms) atIndex:1];
                [enc setFragmentBytes:&batchUniforms length:sizeof(batchUniforms) atIndex:1];

                if (batch.texture_slot >= 0 && batch.texture_slot < (int32_t)[self.gpuTextures count]) {
                    [enc setFragmentTexture:self.gpuTextures[batch.texture_slot] atIndex:0];
                } else if ([self.gpuTextures count] > 0) {
                    [enc setFragmentTexture:self.gpuTextures[0] atIndex:0];
                }

                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:drawCount
                                 indexType:MTLIndexTypeUInt16
                               indexBuffer:self.indexBuffer
                         indexBufferOffset:batch.index_offset * sizeof(uint16_t)];
            }
        } else {
            [enc setVertexBytes:&baseUniforms length:sizeof(baseUniforms) atIndex:1];
            [enc setFragmentBytes:&baseUniforms length:sizeof(baseUniforms) atIndex:1];
            if ([self.gpuTextures count] > 0) {
                [enc setFragmentTexture:self.gpuTextures[0] atIndex:0];
            }
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:safeICount
                             indexType:MTLIndexTypeUInt16
                           indexBuffer:self.indexBuffer
                     indexBufferOffset:0];
        }
        [enc endEncoding];
    }

    if (view.currentDrawable) {
        [cmdBuf presentDrawable:view.currentDrawable];
    }
    [cmdBuf commit];
    MetalRenderer_EndFrame(dt);

    BO1PlayerHUDState hud = PW_GetHUDState();
    NSString *ammoTxt = hud.is_reloading ? @"RECARREGANDO" :
                        [NSString stringWithFormat:@"%d/%d", hud.clip_ammo, hud.reserve_ammo];
    if (hud.game_over) {
        self.hudLabel.text = [NSString stringWithFormat:@"GAME OVER - ROUND %d | KILLS %d | PTS %d",
                              hud.current_round, hud.kills, hud.score];
    } else {
        self.hudLabel.text = [NSString stringWithFormat:@"ROUND %d | ZUMBIS %d | HP %d/%d | PTS %d\n%s [%@]",
                              hud.current_round, hud.zombies_remaining,
                              hud.health, hud.max_health, hud.score,
                              hud.active_weapon_name, ammoTxt];
    }

    self.hitmarkerLabel.hidden = (hud.hitmarker_active == 0);
    self.damageOverlay.alpha = fminf(0.40f, fmaxf(0.0f, hud.damage_flash));
    self.restartButton.hidden = !(hud.paused || hud.game_over);
    [self.pauseButton setTitle:(hud.paused ? @"RESUME" : @"PAUSE") forState:UIControlStateNormal];

    if (hud.interact_prompt[0] != '\0') {
        [self.useButton setTitle:[NSString stringWithUTF8String:hud.interact_prompt] forState:UIControlStateNormal];
        self.useButton.backgroundColor = [UIColor colorWithRed:0.15 green:0.70 blue:0.40 alpha:0.85];
    } else {
        [self.useButton setTitle:@"USE" forState:UIControlStateNormal];
        self.useButton.backgroundColor = [UIColor colorWithRed:0.15 green:0.55 blue:0.85 alpha:0.70];
    }
}

- (void)pauseRenderingAndAudioForBackground {
    self.metalView.paused = YES;
    self.touchForward = 0;
    self.touchRight = 0;
    self.touchButtons = 0;
    if (self.audioEngine.running) {
        [self.audioEngine pause];
    }
    BO1_Engine_HandleInterruption(1);
}

- (void)resumeRenderingAndAudioFromBackground {
    self.lastFrameTime = CACurrentMediaTime();
    self.metalView.paused = NO;
    NSError *error = nil;
    [[AVAudioSession sharedInstance] setActive:YES error:&error];
    if (!self.audioEngine.running) {
        if ([self.audioEngine startAndReturnError:&error]) {
            for (AVAudioPlayerNode *node in self.audioNodes) {
                if (!node.isPlaying) {
                    [node play];
                }
            }
        }
    }
    BO1_Engine_HandleInterruption(0);
}

- (void)handleLowMemoryWarning {
    BO1_Engine_OnMemoryWarning();
}

- (void)handleAudioSessionInterruption:(NSNotification *)notification {
    NSDictionary *userInfo = notification.userInfo;
    NSNumber *typeNumber = userInfo[AVAudioSessionInterruptionTypeKey];
    if (!typeNumber) return;
    AVAudioSessionInterruptionType type = (AVAudioSessionInterruptionType)[typeNumber unsignedIntegerValue];
    if (type == AVAudioSessionInterruptionTypeBegan) {
        [self pauseRenderingAndAudioForBackground];
    } else if (type == AVAudioSessionInterruptionTypeEnded) {
        NSNumber *optionsNumber = userInfo[AVAudioSessionInterruptionOptionKey];
        if (!optionsNumber || ([optionsNumber unsignedIntegerValue] & AVAudioSessionInterruptionOptionShouldResume)) {
            [self resumeRenderingAndAudioFromBackground];
        }
    }
}

- (void)handleAudioRouteChange:(NSNotification *)notification {
    NSNumber *reasonNumber = notification.userInfo[AVAudioSessionRouteChangeReasonKey];
    if (!reasonNumber) return;
    AVAudioSessionRouteChangeReason reason = (AVAudioSessionRouteChangeReason)[reasonNumber unsignedIntegerValue];
    if (reason == AVAudioSessionRouteChangeReasonOldDeviceUnavailable) {
        for (AVAudioPlayerNode *node in self.audioNodes) {
            [node stop];
        }
        [self pauseRenderingAndAudioForBackground];
    }
}

- (void)handleAudioEngineConfigurationChange:(NSNotification *)notification {
    (void)notification;
    if (self.audioEngine && !self.audioEngine.running && !self.metalView.paused) {
        NSError *err = nil;
        if ([self.audioEngine startAndReturnError:&err]) {
            for (AVAudioPlayerNode *node in self.audioNodes) {
                if (!node.isPlaying) {
                    [node play];
                }
            }
        }
    }
}

- (void)updateThermalTelemetry {
    NSProcessInfoThermalState state = [[NSProcessInfo processInfo] thermalState];
    int mapped = 0;
    switch (state) {
        case NSProcessInfoThermalStateNominal:  mapped = 0; break;
        case NSProcessInfoThermalStateFair:     mapped = 1; break;
        case NSProcessInfoThermalStateSerious:  mapped = 2; break;
        case NSProcessInfoThermalStateCritical: mapped = 3; break;
        default: mapped = -1; break;
    }
    Telemetry_SetThermalState(mapped);
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    if (self.audioEngine.running) {
        [self.audioEngine stop];
    }
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
}

@end
#else
#include "BO1ViewController.h"
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"

void BO1_iOS_App_Simulate(void) {
    BO1_Engine_Init(64);
    MetalRenderer_Init(2556, 1179);
    BO1_Engine_StartIndependentSession("bunker51_independent");
    BO1_Engine_Frame(1.0f / 60.0f);
    MetalRenderer_BeginFrame();
    MetalRenderScene_SubmitWorld();
    MetalRenderer_EndFrame(1.0f / 60.0f);
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
}
#endif
