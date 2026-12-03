#include "xcode_gen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

static int EnsureDir(const char* path) {
    if (mkdir(path, 0755) == 0 || errno == EEXIST) {
        return 1;
    }
    return 0;
}

static int FileExists(const char* path) {
    FILE* f = fopen(path, "r");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

static void ResolveProjectBase(char* out_base, size_t max_len) {
    if (FileExists("bo1z-ios/include/bo1_engine.h")) {
        snprintf(out_base, max_len, "bo1z-ios");
    } else if (FileExists("include/bo1_engine.h")) {
        snprintf(out_base, max_len, ".");
    } else if (FileExists("../include/bo1_engine.h")) {
        snprintf(out_base, max_len, "..");
    } else {
        snprintf(out_base, max_len, ".");
    }
}

typedef struct {
    const char* file_id;
    const char* build_id;
    const char* name;
    const char* path;
    const char* filetype;
} XcodeSourceItem;

int XcodeGen_GenerateProject(void) {
    printf("[XCODE GEN] Gerando projeto Xcode completo (BO1ZombiesiOS.xcodeproj) para arm64...\n");

    char base_dir[64];
    ResolveProjectBase(base_dir, sizeof(base_dir));

    char proj_dir[256];
    char xcshared_dir[512];
    char schemes_dir[768];
    snprintf(proj_dir, sizeof(proj_dir), "%s/BO1ZombiesiOS.xcodeproj", base_dir);
    snprintf(xcshared_dir, sizeof(xcshared_dir), "%s/xcshareddata", proj_dir);
    snprintf(schemes_dir, sizeof(schemes_dir), "%s/xcschemes", xcshared_dir);

    if (!EnsureDir(proj_dir) || !EnsureDir(xcshared_dir) || !EnsureDir(schemes_dir)) {
        fprintf(stderr, "[XCODE GEN] Erro ao criar diretorios em \"%s\"\n", proj_dir);
        return 0;
    }

    static const XcodeSourceItem sources[] = {
        { "F10001", "B10001", "bo1_memory.cpp",            "src/bo1_memory.cpp",            "sourcecode.cpp.cpp" },
        { "F10002", "B10002", "bo1_math.cpp",              "src/bo1_math.cpp",              "sourcecode.cpp.cpp" },
        { "F10003", "B10003", "bo1_cmd.cpp",               "src/bo1_cmd.cpp",               "sourcecode.cpp.cpp" },
        { "F10004", "B10004", "bo1_fastfile.cpp",          "src/bo1_fastfile.cpp",          "sourcecode.cpp.cpp" },
        { "F10005", "B10005", "bo1_metal_pipeline.cpp",    "src/bo1_metal_pipeline.cpp",    "sourcecode.cpp.cpp" },
        { "F10006", "B10006", "bo1_engine.cpp",            "src/bo1_engine.cpp",            "sourcecode.cpp.cpp" },
        { "F10007", "B10007", "bo1_diagnostics.cpp",       "src/bo1_diagnostics.cpp",       "sourcecode.cpp.cpp" },
        { "F10008", "B10008", "bo1_entity.cpp",            "src/bo1_entity.cpp",            "sourcecode.cpp.cpp" },
        { "F10009", "B10009", "bo1_gamestate.cpp",         "src/bo1_gamestate.cpp",         "sourcecode.cpp.cpp" },
        { "F10010", "B10010", "bo1_events.cpp",            "src/bo1_events.cpp",            "sourcecode.cpp.cpp" },
        { "F10011", "B10011", "bo1_zones.cpp",             "src/bo1_zones.cpp",             "sourcecode.cpp.cpp" },
        { "F10012", "B10012", "bo1_spawner.cpp",           "src/bo1_spawner.cpp",           "sourcecode.cpp.cpp" },
        { "F10013", "B10013", "bo1_assets.cpp",            "src/bo1_assets.cpp",            "sourcecode.cpp.cpp" },
        { "F10014", "B10014", "bo1_player_weapons.cpp",    "src/bo1_player_weapons.cpp",    "sourcecode.cpp.cpp" },
        { "F10015", "B10015", "bo1_zlib.cpp",              "src/bo1_zlib.cpp",              "sourcecode.cpp.cpp" },
        { "F10016", "B10016", "bo1_asset_loaders.cpp",     "src/bo1_asset_loaders.cpp",     "sourcecode.cpp.cpp" },
        { "F10017", "B10017", "bo1_map_loader.cpp",        "src/bo1_map_loader.cpp",        "sourcecode.cpp.cpp" },
        { "F10018", "B10018", "bo1_ios_import.cpp",        "src/bo1_ios_import.cpp",        "sourcecode.cpp.cpp" },
        { "F10019", "B10019", "bo1_audio_vfx.cpp",         "src/bo1_audio_vfx.cpp",         "sourcecode.cpp.cpp" },
        { "F10020", "B10020", "main.mm",                   "ios_app/main.mm",               "sourcecode.cpp.objcpp" },
        { "F10021", "B10021", "AppDelegate.mm",            "ios_app/AppDelegate.mm",        "sourcecode.cpp.objcpp" },
        { "F10022", "B10022", "BO1ViewController.mm",      "ios_app/BO1ViewController.mm",  "sourcecode.cpp.objcpp" },
        { "F10023", "B10023", "SceneDelegate.mm",          "ios_app/SceneDelegate.mm",      "sourcecode.cpp.objcpp" }
    };
    const int num_sources = (int)(sizeof(sources) / sizeof(sources[0]));

    static const XcodeSourceItem frameworks[] = {
        { "FW0001", "BFW001", "UIKit.framework",                   "System/Library/Frameworks/UIKit.framework",                   "wrapper.framework" },
        { "FW0002", "BFW002", "Metal.framework",                   "System/Library/Frameworks/Metal.framework",                   "wrapper.framework" },
        { "FW0003", "BFW003", "MetalKit.framework",                "System/Library/Frameworks/MetalKit.framework",                "wrapper.framework" },
        { "FW0004", "BFW004", "QuartzCore.framework",              "System/Library/Frameworks/QuartzCore.framework",              "wrapper.framework" },
        { "FW0005", "BFW005", "Foundation.framework",              "System/Library/Frameworks/Foundation.framework",              "wrapper.framework" },
        { "FW0006", "BFW006", "GameController.framework",          "System/Library/Frameworks/GameController.framework",          "wrapper.framework" },
        { "FW0007", "BFW007", "UniformTypeIdentifiers.framework","System/Library/Frameworks/UniformTypeIdentifiers.framework","wrapper.framework" },
        { "FW0008", "BFW008", "AVFoundation.framework",            "System/Library/Frameworks/AVFoundation.framework",            "wrapper.framework" }
    };
    const int num_frameworks = (int)(sizeof(frameworks) / sizeof(frameworks[0]));

    char pbx_path[512];
    snprintf(pbx_path, sizeof(pbx_path), "%s/project.pbxproj", proj_dir);
    FILE* fp = fopen(pbx_path, "w");
    if (!fp) {
        fprintf(stderr, "[XCODE GEN] Erro ao abrir \"%s\" para escrita\n", pbx_path);
        return 0;
    }

    fprintf(fp, "// !$*UTF8*$!\n{\n\tarchiveVersion = 1;\n\tclasses = {\n\t};\n\tobjectVersion = 56;\n\tobjects = {\n");

    fprintf(fp, "\n/* Begin PBXBuildFile section */\n");
    for (int i = 0; i < num_sources; i++) {
        fprintf(fp, "\t\t%s /* %s in Sources */ = {isa = PBXBuildFile; fileRef = %s /* %s */; };\n",
                sources[i].build_id, sources[i].name, sources[i].file_id, sources[i].name);
    }
    for (int i = 0; i < num_frameworks; i++) {
        fprintf(fp, "\t\t%s /* %s in Frameworks */ = {isa = PBXBuildFile; fileRef = %s /* %s */; };\n",
                frameworks[i].build_id, frameworks[i].name, frameworks[i].file_id, frameworks[i].name);
    }
    fprintf(fp, "/* End PBXBuildFile section */\n");

    fprintf(fp, "\n/* Begin PBXFileReference section */\n");
    fprintf(fp, "\t\tPROD001 /* BO1ZombiesiOS.app */ = {isa = PBXFileReference; explicitFileType = wrapper.application; includeInIndex = 0; path = BO1ZombiesiOS.app; sourceTree = BUILT_PRODUCTS_DIR; };\n");
    fprintf(fp, "\t\tPLIST01 /* Info.plist */ = {isa = PBXFileReference; lastKnownFileType = text.plist.xml; name = Info.plist; path = ios_app/Info.plist; sourceTree = \"<group>\"; };\n");
    fprintf(fp, "\t\tH10001 /* bo1_fastfile.h */ = {isa = PBXFileReference; lastKnownFileType = sourcecode.c.h; name = bo1_fastfile.h; path = include/bo1_fastfile.h; sourceTree = \"<group>\"; };\n");
    fprintf(fp, "\t\tH10002 /* bo1_zlib.h */ = {isa = PBXFileReference; lastKnownFileType = sourcecode.c.h; name = bo1_zlib.h; path = include/bo1_zlib.h; sourceTree = \"<group>\"; };\n");
    fprintf(fp, "\t\tH10003 /* bo1_ios_import.h */ = {isa = PBXFileReference; lastKnownFileType = sourcecode.c.h; name = bo1_ios_import.h; path = include/bo1_ios_import.h; sourceTree = \"<group>\"; };\n");
    fprintf(fp, "\t\tH10004 /* bo1_engine.h */ = {isa = PBXFileReference; lastKnownFileType = sourcecode.c.h; name = bo1_engine.h; path = include/bo1_engine.h; sourceTree = \"<group>\"; };\n");
    fprintf(fp, "\t\tH10005 /* BO1ViewController.h */ = {isa = PBXFileReference; lastKnownFileType = sourcecode.c.h; name = BO1ViewController.h; path = ios_app/BO1ViewController.h; sourceTree = \"<group>\"; };\n");
    for (int i = 0; i < num_sources; i++) {
        fprintf(fp, "\t\t%s /* %s */ = {isa = PBXFileReference; lastKnownFileType = %s; name = %s; path = %s; sourceTree = \"<group>\"; };\n",
                sources[i].file_id, sources[i].name, sources[i].filetype, sources[i].name, sources[i].path);
    }
    for (int i = 0; i < num_frameworks; i++) {
        fprintf(fp, "\t\t%s /* %s */ = {isa = PBXFileReference; lastKnownFileType = %s; name = %s; path = %s; sourceTree = SDKROOT; };\n",
                frameworks[i].file_id, frameworks[i].name, frameworks[i].filetype, frameworks[i].name, frameworks[i].path);
    }
    fprintf(fp, "/* End PBXFileReference section */\n");

    fprintf(fp, "\n/* Begin PBXFrameworksBuildPhase section */\n");
    fprintf(fp, "\t\tFWPHASE1 /* Frameworks */ = {\n\t\t\tisa = PBXFrameworksBuildPhase;\n\t\t\tbuildActionMask = 2147483647;\n\t\t\tfiles = (\n");
    for (int i = 0; i < num_frameworks; i++) {
        fprintf(fp, "\t\t\t\t%s /* %s in Frameworks */,\n", frameworks[i].build_id, frameworks[i].name);
    }
    fprintf(fp, "\t\t\t);\n\t\t\trunOnlyForDeploymentPostprocessing = 0;\n\t\t};\n");
    fprintf(fp, "/* End PBXFrameworksBuildPhase section */\n");

    fprintf(fp, "\n/* Begin PBXGroup section */\n");
    fprintf(fp, "\t\tGRPMAIN = {\n\t\t\tisa = PBXGroup;\n\t\t\tchildren = (\n\t\t\t\tGRPSRC,\n\t\t\t\tGRPFW,\n\t\t\t\tGRPPROD,\n\t\t\t);\n\t\t\tsourceTree = \"<group>\";\n\t\t};\n");
    fprintf(fp, "\t\tGRPSRC = {\n\t\t\tisa = PBXGroup;\n\t\t\tchildren = (\n\t\t\t\tPLIST01,\n\t\t\t\tH10001 /* bo1_fastfile.h */,\n\t\t\t\tH10002 /* bo1_zlib.h */,\n\t\t\t\tH10003 /* bo1_ios_import.h */,\n\t\t\t\tH10004 /* bo1_engine.h */,\n\t\t\t\tH10005 /* BO1ViewController.h */,\n");
    for (int i = 0; i < num_sources; i++) {
        fprintf(fp, "\t\t\t\t%s /* %s */,\n", sources[i].file_id, sources[i].name);
    }
    fprintf(fp, "\t\t\t);\n\t\t\tname = Sources;\n\t\t\tsourceTree = \"<group>\";\n\t\t};\n");
    fprintf(fp, "\t\tGRPFW = {\n\t\t\tisa = PBXGroup;\n\t\t\tchildren = (\n");
    for (int i = 0; i < num_frameworks; i++) {
        fprintf(fp, "\t\t\t\t%s /* %s */,\n", frameworks[i].file_id, frameworks[i].name);
    }
    fprintf(fp, "\t\t\t);\n\t\t\tname = Frameworks;\n\t\t\tsourceTree = \"<group>\";\n\t\t};\n");
    fprintf(fp, "\t\tGRPPROD = {\n\t\t\tisa = PBXGroup;\n\t\t\tchildren = (\n\t\t\t\tPROD001,\n\t\t\t);\n\t\t\tname = Products;\n\t\t\tsourceTree = \"<group>\";\n\t\t};\n");
    fprintf(fp, "/* End PBXGroup section */\n");

    fprintf(fp, "\n/* Begin PBXNativeTarget section */\n");
    fprintf(fp, "\t\tTGT001 /* BO1ZombiesiOS */ = {\n");
    fprintf(fp, "\t\t\tisa = PBXNativeTarget;\n");
    fprintf(fp, "\t\t\tbuildConfigurationList = CFGLIST_TGT;\n");
    fprintf(fp, "\t\t\tbuildPhases = (SRCPHASE1, FWPHASE1, RESPHASE1);\n");
    fprintf(fp, "\t\t\tbuildRules = ();\n");
    fprintf(fp, "\t\t\tdependencies = ();\n");
    fprintf(fp, "\t\t\tname = BO1ZombiesiOS;\n");
    fprintf(fp, "\t\t\tproductName = BO1ZombiesiOS;\n");
    fprintf(fp, "\t\t\tproductReference = PROD001;\n");
    fprintf(fp, "\t\t\tproductType = \"com.apple.product-type.application\";\n");
    fprintf(fp, "\t\t};\n");
    fprintf(fp, "/* End PBXNativeTarget section */\n");

    fprintf(fp, "\n/* Begin PBXProject section */\n");
    fprintf(fp, "\t\tPROJROOT /* Project object */ = {\n");
    fprintf(fp, "\t\t\tisa = PBXProject;\n");
    fprintf(fp, "\t\t\tattributes = { BuildIndependentTargetsInParallel = 1; LastUpgradeCheck = 1500; };\n");
    fprintf(fp, "\t\t\tbuildConfigurationList = CFGLIST_PRJ;\n");
    fprintf(fp, "\t\t\tcompatibilityVersion = \"Xcode 14.0\";\n");
    fprintf(fp, "\t\t\tdevelopmentRegion = en;\n");
    fprintf(fp, "\t\t\thasScannedForEncryptedResources = 0;\n");
    fprintf(fp, "\t\t\tknownRegions = (en, Base);\n");
    fprintf(fp, "\t\t\tmainGroup = GRPMAIN;\n");
    fprintf(fp, "\t\t\tproductRefGroup = GRPPROD;\n");
    fprintf(fp, "\t\t\tprojectDirPath = \"\";\n");
    fprintf(fp, "\t\t\tprojectRoot = \"\";\n");
    fprintf(fp, "\t\t\ttargets = (TGT001);\n");
    fprintf(fp, "\t\t};\n");
    fprintf(fp, "/* End PBXProject section */\n");

    fprintf(fp, "\n/* Begin PBXResourcesBuildPhase section */\n");
    fprintf(fp, "\t\tRESPHASE1 = {isa = PBXResourcesBuildPhase; buildActionMask = 2147483647; files = (); runOnlyForDeploymentPostprocessing = 0; };\n");
    fprintf(fp, "/* End PBXResourcesBuildPhase section */\n");

    fprintf(fp, "\n/* Begin PBXSourcesBuildPhase section */\n");
    fprintf(fp, "\t\tSRCPHASE1 = {\n\t\t\tisa = PBXSourcesBuildPhase;\n\t\t\tbuildActionMask = 2147483647;\n\t\t\tfiles = (\n");
    for (int i = 0; i < num_sources; i++) {
        fprintf(fp, "\t\t\t\t%s /* %s in Sources */,\n", sources[i].build_id, sources[i].name);
    }
    fprintf(fp, "\t\t\t);\n\t\t\trunOnlyForDeploymentPostprocessing = 0;\n\t\t};\n");
    fprintf(fp, "/* End PBXSourcesBuildPhase section */\n");

    fprintf(fp, "\n/* Begin XCBuildConfiguration section */\n");
    const char* cfgs[2] = { "Debug", "Release" };
    const char* prj_ids[2] = { "PRJ_DBG", "PRJ_REL" };
    const char* tgt_ids[2] = { "TGT_DBG", "TGT_REL" };
    for (int c = 0; c < 2; c++) {
        fprintf(fp, "\t\t%s /* %s */ = {\n\t\t\tisa = XCBuildConfiguration;\n\t\t\tbuildSettings = {\n", prj_ids[c], cfgs[c]);
        fprintf(fp, "\t\t\t\tARCHS = arm64;\n");
        fprintf(fp, "\t\t\t\tCLANG_CXX_LANGUAGE_STANDARD = \"c++20\";\n");
        fprintf(fp, "\t\t\t\tIPHONEOS_DEPLOYMENT_TARGET = 15.0;\n");
        fprintf(fp, "\t\t\t\tSDKROOT = iphoneos;\n");
        fprintf(fp, "\t\t\t\tTARGETED_DEVICE_FAMILY = \"1,2\";\n");
        fprintf(fp, "\t\t\t\tENABLE_BITCODE = NO;\n");
        fprintf(fp, "\t\t\t\tDEAD_CODE_STRIPPING = YES;\n");
        fprintf(fp, "\t\t\t\tCLANG_WARN_OBJC_IMPLICIT_RETAIN_SELF = YES;\n");
        fprintf(fp, "\t\t\t\tMTL_ENABLE_DEBUG_INFO = %s;\n", c == 0 ? "INCLUDE_SOURCE" : "NO");
        fprintf(fp, "\t\t\t\tDEBUG_INFORMATION_FORMAT = \"%s\";\n", c == 0 ? "dwarf" : "dwarf-with-dsym");
        if (c == 1) {
            fprintf(fp, "\t\t\t\tVALIDATE_PRODUCT = YES;\n");
        }
        fprintf(fp, "\t\t\t\tALWAYS_SEARCH_USER_PATHS = NO;\n");
        fprintf(fp, "\t\t\t\tGCC_OPTIMIZATION_LEVEL = %s;\n", c == 0 ? "0" : "s");
        fprintf(fp, "\t\t\t};\n\t\t\tname = %s;\n\t\t};\n", cfgs[c]);

        fprintf(fp, "\t\t%s /* %s */ = {\n\t\t\tisa = XCBuildConfiguration;\n\t\t\tbuildSettings = {\n", tgt_ids[c], cfgs[c]);
        fprintf(fp, "\t\t\t\tPRODUCT_NAME = BO1ZombiesiOS;\n");
        fprintf(fp, "\t\t\t\tPRODUCT_BUNDLE_IDENTIFIER = org.bo1port.zombies.ios;\n");
        fprintf(fp, "\t\t\t\tINFOPLIST_FILE = ios_app/Info.plist;\n");
        fprintf(fp, "\t\t\t\tGENERATE_INFOPLIST_FILE = NO;\n");
        fprintf(fp, "\t\t\t\tHEADER_SEARCH_PATHS = (\"$(SRCROOT)/include\", \"$(SRCROOT)/ios_app\");\n");
        fprintf(fp, "\t\t\t\tOTHER_LDFLAGS = ();\n");
        fprintf(fp, "\t\t\t\tCODE_SIGN_STYLE = Automatic;\n");
        fprintf(fp, "\t\t\t\tCLANG_ENABLE_OBJC_ARC = YES;\n");
        fprintf(fp, "\t\t\t};\n\t\t\tname = %s;\n\t\t};\n", cfgs[c]);
    }
    fprintf(fp, "/* End XCBuildConfiguration section */\n");

    fprintf(fp, "\n/* Begin XCConfigurationList section */\n");
    fprintf(fp, "\t\tCFGLIST_PRJ = {isa = XCConfigurationList; buildConfigurations = (PRJ_DBG, PRJ_REL); defaultConfigurationIsVisible = 0; defaultConfigurationName = Release; };\n");
    fprintf(fp, "\t\tCFGLIST_TGT = {isa = XCConfigurationList; buildConfigurations = (TGT_DBG, TGT_REL); defaultConfigurationIsVisible = 0; defaultConfigurationName = Release; };\n");
    fprintf(fp, "/* End XCConfigurationList section */\n");

    fprintf(fp, "\t};\n\trootObject = PROJROOT;\n}\n");
    fclose(fp);

    // Gerar scheme compartilhado completo para xcodebuild -scheme BO1ZombiesiOS archive
    char scheme_path[1024];
    snprintf(scheme_path, sizeof(scheme_path), "%s/BO1ZombiesiOS.xcscheme", schemes_dir);
    FILE* sfp = fopen(scheme_path, "w");
    if (sfp) {
        fprintf(sfp,
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<Scheme LastUpgradeVersion=\"1500\" version=\"1.7\">\n"
            "  <BuildAction parallelizeBuildables=\"YES\" buildImplicitDependencies=\"YES\">\n"
            "    <BuildActionEntries>\n"
            "      <BuildActionEntry buildForTesting=\"YES\" buildForRunning=\"YES\" buildForProfiling=\"YES\" buildForArchiving=\"YES\" buildForAnalyzing=\"YES\">\n"
            "        <BuildableReference BuildableIdentifier=\"primary\" BlueprintIdentifier=\"TGT001\" BuildableName=\"BO1ZombiesiOS.app\" BlueprintName=\"BO1ZombiesiOS\" ReferencedContainer=\"container:BO1ZombiesiOS.xcodeproj\"/>\n"
            "      </BuildActionEntry>\n"
            "    </BuildActionEntries>\n"
            "  </BuildAction>\n"
            "  <TestAction buildConfiguration=\"Debug\" selectedDebuggerIdentifier=\"Xcode.DebuggerFoundation.Debugger.LLDB\" selectedLauncherIdentifier=\"Xcode.DebuggerFoundation.Launcher.LLDB\" shouldUseLaunchSchemeArgsEnv=\"YES\">\n"
            "  </TestAction>\n"
            "  <LaunchAction buildConfiguration=\"Debug\" selectedDebuggerIdentifier=\"Xcode.DebuggerFoundation.Debugger.LLDB\" selectedLauncherIdentifier=\"Xcode.DebuggerFoundation.Launcher.LLDB\" launchStyle=\"0\" useCustomWorkingDirectory=\"NO\" ignoresPersistentStateOnLaunch=\"NO\" debugDocumentVersioning=\"YES\" allowLocationSimulation=\"YES\">\n"
            "    <BuildableProductRunnable runnableDebuggingMode=\"0\">\n"
            "      <BuildableReference BuildableIdentifier=\"primary\" BlueprintIdentifier=\"TGT001\" BuildableName=\"BO1ZombiesiOS.app\" BlueprintName=\"BO1ZombiesiOS\" ReferencedContainer=\"container:BO1ZombiesiOS.xcodeproj\"/>\n"
            "    </BuildableProductRunnable>\n"
            "  </LaunchAction>\n"
            "  <ProfileAction buildConfiguration=\"Release\" shouldUseLaunchSchemeArgsEnv=\"YES\" savedToolIdentifier=\"\" useCustomWorkingDirectory=\"NO\" debugDocumentVersioning=\"YES\">\n"
            "    <BuildableProductRunnable runnableDebuggingMode=\"0\">\n"
            "      <BuildableReference BuildableIdentifier=\"primary\" BlueprintIdentifier=\"TGT001\" BuildableName=\"BO1ZombiesiOS.app\" BlueprintName=\"BO1ZombiesiOS\" ReferencedContainer=\"container:BO1ZombiesiOS.xcodeproj\"/>\n"
            "    </BuildableProductRunnable>\n"
            "  </ProfileAction>\n"
            "  <AnalyzeAction buildConfiguration=\"Debug\">\n"
            "  </AnalyzeAction>\n"
            "  <ArchiveAction buildConfiguration=\"Release\" revealArchiveInOrganizer=\"YES\">\n"
            "  </ArchiveAction>\n"
            "</Scheme>\n");
        fclose(sfp);
    }

    printf("[XCODE GEN] Projeto Xcode completo gerado em \"%s\" (%d fontes, %d frameworks).\n",
           proj_dir, num_sources, num_frameworks);
    return 1;
}
