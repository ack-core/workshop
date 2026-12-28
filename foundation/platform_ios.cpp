
#ifdef PLATFORM_IOS

#include "platform_ios.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <unordered_map>

#include <UIKit/UIKit.h>
#include <MetalKit/MetalKit.h>
#include <GameController/GameController.h>

namespace {
    const unsigned BUFFER_SIZE = 65536;
    const float GAMEPAD_DEAD_ZONE = 0.15f;
    char g_buffer[BUFFER_SIZE];
    
    std::weak_ptr<foundation::PlatformInterface> g_instance;
    util::callback<void(float)> g_updateAndDraw;
    
    float g_nativeScreenWidth = 1.0f;
    float g_nativeScreenHeight = 1.0f;
    float g_nativeScreenScale = 1.0f;
    
    MTKView *g_mtkView = nil;
    
    foundation::EventHandlerToken g_tokenCounter = reinterpret_cast<foundation::EventHandlerToken>(0x100);
    
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const std::string &, const std::string &)>>> g_editorHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformPointerEventArgs &)>>> g_pointerHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformKeyboardEventArgs &)>>> g_keyboardHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformGamepadEventArgs &)>>> g_gamepadHandlers;

    struct GamepadState {
        foundation::PlatformGamepadEventArgs args;
        bool menu = false;
    };

    std::vector<GamepadState> g_gamepads;

    template <typename L> void removeHandler(L &list, foundation::EventHandlerToken token) {
        for (auto index = list.begin(); index != list.end(); ++index) {
            if (index->first == token) {
                index->first = foundation::INVALID_EVENT_TOKEN;
                return;
            }
        }
    }
    template <typename L, typename... A> void dispatchHandlers(L &list, A &&...args) {
        for (auto &index : list) {
            if (index.first != foundation::INVALID_EVENT_TOKEN && index.second(args...)) {
                break;
            }
        }
    }
    template <typename... L> void cleanupHandlers(L &...lists) {
        (lists.remove_if([](const auto &item) { return item.first == foundation::INVALID_EVENT_TOKEN; }), ...);
    }

    math::vector2f gamepadAxis(GCControllerDirectionPad *stick) {
        const math::vector2f axis = math::vector2f(stick.xAxis.value, stick.yAxis.value);
        return axis.length() > GAMEPAD_DEAD_ZONE ? axis : math::vector2f(0.0f);
    }

    void gamepadEvent(std::size_t id, GamepadState &state, const GamepadState &current) {
        using Args = foundation::PlatformGamepadEventArgs;
        Args args;
        args.gamepadID = id;
        args.leftAxis = current.args.leftAxis;
        args.rightAxis = current.args.rightAxis;

        if (current.args.leftAxis != state.args.leftAxis || current.args.rightAxis != state.args.rightAxis) {
            args.type = Args::EventType::AXIS;
            dispatchHandlers(g_gamepadHandlers, args);
        }
        for (Args::Buttons Args::*set : {&Args::left, &Args::right}) {
            for (bool Args::Buttons::*button : {&Args::Buttons::north, &Args::Buttons::east, &Args::Buttons::west, &Args::Buttons::south}) {
                if ((current.args.*set).*button != (state.args.*set).*button) {
                    Args buttonArgs = args;
                    buttonArgs.type = (current.args.*set).*button ? Args::EventType::PRESSED : Args::EventType::RELEASED;
                    (buttonArgs.*set).*button = true;
                    dispatchHandlers(g_gamepadHandlers, buttonArgs);
                }
            }
        }
        if (current.menu && !state.menu) {
            args.type = Args::EventType::MENU;
            dispatchHandlers(g_gamepadHandlers, args);
        }

        state = current;
    }

    void pollGamepads() {
        NSArray<GCController *> *controllers = GCController.controllers;
        g_gamepads.resize(std::max(g_gamepads.size(), std::size_t(controllers.count)));

        for (std::size_t i = 0; i < g_gamepads.size(); i++) {
            GCExtendedGamepad *pad = i < controllers.count ? controllers[i].extendedGamepad : nil;
            const auto pressed = [](GCControllerButtonInput *button) -> bool { return button.pressed; };
            GamepadState current;

            if (pad != nil) {
                current.menu = pressed(pad.buttonMenu);
                current.args.leftAxis = gamepadAxis(pad.leftThumbstick);
                current.args.rightAxis = gamepadAxis(pad.rightThumbstick);
                current.args.left = { pressed(pad.dpad.up), pressed(pad.dpad.right), pressed(pad.dpad.left), pressed(pad.dpad.down) };
                current.args.right = { pressed(pad.buttonY), pressed(pad.buttonB), pressed(pad.buttonX), pressed(pad.buttonA) };
            }
            gamepadEvent(i, g_gamepads[i], current);
        }

        g_gamepads.resize(controllers.count);
    }

    std::vector<std::unique_ptr<foundation::AsyncTask>> g_foregroundQueue;
    std::mutex g_foregroundMutex;
    std::size_t g_asyncWorkCount = 0;
    foundation::PlatformInterface::StatInfo g_statistics;
    
    struct BackgroundThread {
        std::thread thread;
        std::mutex mutex;
        std::condition_variable notifier;
        std::list<std::unique_ptr<foundation::AsyncTask>> queue;
    };
    
    BackgroundThread g_io;
    BackgroundThread g_worker;
    
    void backgroundThreadLoop(BackgroundThread &threadData) {
        printf("[PLATFORM] Background Thread started\n");
        
        while (g_instance.use_count() != 0) {
            std::unique_ptr<foundation::AsyncTask> task = nullptr;
            
            {
                std::unique_lock<std::mutex> guard(threadData.mutex);
                
                while (threadData.queue.empty()) {
                    threadData.notifier.wait(guard);
                }
                
                task = std::move(threadData.queue.front());
                threadData.queue.pop_front();
            }
            
            if (task) {
                task->executeInBackground();
                std::unique_lock<std::mutex> guard(g_foregroundMutex);
                g_foregroundQueue.emplace_back(std::move(task));
            }
        }
    }
    void backgroundThreadPush(BackgroundThread &threadData, std::unique_ptr<foundation::AsyncTask> &&task) {
        g_asyncWorkCount++;
        {
            std::lock_guard<std::mutex> guard(threadData.mutex);
            threadData.queue.emplace_back(std::move(task));
        }
        threadData.notifier.notify_one();
    }
}

//--------------------------------------------------------------------------------------------------------------------------------
// IOS Stuff

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end

@interface ViewDelegate : NSObject <MTKViewDelegate>
@end

@interface RootViewController : UIViewController<UIKeyInput>
@end

@implementation AppDelegate
{
    UIWindow *_window;
    RootViewController *_controller;
}
- (instancetype)init {
    if (self = [super init]) {
    
    }
    return self;
}
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    if (application.applicationState != UIApplicationStateBackground) {
        g_nativeScreenScale = UIScreen.mainScreen.scale;
#if defined(IS_TESTS)
        CGRect frame = CGRectMake(0, 0, foundation::TESTING_RENDER_WIDTH / g_nativeScreenScale, foundation::TESTING_RENDER_HEIGHT / g_nativeScreenScale);
#else
        CGRect frame = UIScreen.mainScreen.bounds;
#endif
        _controller = [[RootViewController alloc] init];
        _window = [[UIWindow alloc] initWithFrame:frame];
        _window.rootViewController = _controller;

        g_nativeScreenWidth = frame.size.width * g_nativeScreenScale;
        g_nativeScreenHeight = frame.size.height * g_nativeScreenScale;
        
        [_window makeKeyAndVisible];
    }
    return YES;
}
@end

@implementation ViewDelegate
-(nonnull instancetype)init {
	self = [super init];
	if (self) {
        
	}
	
	return self;
}

- (void)drawInMTKView:(nonnull MTKView *)view {
    static std::vector<std::unique_ptr<foundation::AsyncTask>> foregroundQueue;
    static std::chrono::time_point<std::chrono::high_resolution_clock> prevFrameTime = std::chrono::high_resolution_clock::now();
    auto curFrameTime = std::chrono::high_resolution_clock::now();
    float dt = float(std::chrono::duration_cast<std::chrono::milliseconds>(curFrameTime - prevFrameTime).count()) / 1000.0f;
    
    {
        std::unique_lock<std::mutex> guard(g_foregroundMutex);
        for (auto &task : g_foregroundQueue) {
            foregroundQueue.emplace_back(std::move(task));
        }
        g_foregroundQueue.clear();
    }
    
    for (auto &task : foregroundQueue) {
        task->executeInMainThread();
        g_asyncWorkCount--;
    }
    foregroundQueue.clear();
    pollGamepads();

    if (g_updateAndDraw) {
        @autoreleasepool {
            g_updateAndDraw(dt);
        }
    }

    cleanupHandlers(g_editorHandlers, g_pointerHandlers, g_keyboardHandlers, g_gamepadHandlers);
    prevFrameTime = curFrameTime;
}

- (void)mtkView:(nonnull MTKView *)view drawableSizeWillChange:(CGSize)size {

}
@end

@implementation RootViewController
{
    ViewDelegate *_delegate;
}
- (void)loadView
{
    g_mtkView = [[MTKView alloc] init];
    self.view = g_mtkView;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    _delegate = [[ViewDelegate alloc] init];
    
	g_mtkView.multipleTouchEnabled = YES;
	g_mtkView.preferredFramesPerSecond = 30;
    g_mtkView.autoResizeDrawable = NO;
	g_mtkView.depthStencilPixelFormat = MTLPixelFormatDepth32Float;
    g_mtkView.depthStencilAttachmentTextureUsage = MTLTextureUsageRenderTarget;
    g_mtkView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    g_mtkView.clearDepth = 0.0f;
    g_mtkView.sampleCount = 1;
	g_mtkView.delegate = _delegate;
}
- (BOOL)hasText { return NO; }
- (BOOL)canBecomeFirstResponder { return NO; }
- (void)insertText:(NSString *)text {
    
}
- (void)deleteBackward {
    
}
- (BOOL)shouldAutorotate { return NO; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event {
    for (UITouch *item in touches) {
        foundation::PlatformPointerEventArgs args;
        args.type = foundation::PlatformPointerEventArgs::EventType::START;
        args.pointerID = std::size_t(item);
        args.coordinateX = [item locationInView:nil].x * g_nativeScreenScale;
        args.coordinateY = [item locationInView:nil].y * g_nativeScreenScale;

        dispatchHandlers(g_pointerHandlers, args);
    }
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event {
    for (UITouch *item in touches) {
        foundation::PlatformPointerEventArgs args;
        args.type = foundation::PlatformPointerEventArgs::EventType::MOVE;
        args.pointerID = std::size_t(item);
        args.coordinateX = [item locationInView:nil].x * g_nativeScreenScale;
        args.coordinateY = [item locationInView:nil].y * g_nativeScreenScale;

        dispatchHandlers(g_pointerHandlers, args);
    }
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event {
    for (UITouch *item in touches) {
        foundation::PlatformPointerEventArgs args;
        args.type = foundation::PlatformPointerEventArgs::EventType::FINISH;
        args.pointerID = std::size_t(item);
        args.coordinateX = [item locationInView:nil].x * g_nativeScreenScale;
        args.coordinateY = [item locationInView:nil].y * g_nativeScreenScale;

        dispatchHandlers(g_pointerHandlers, args);
    }
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event {
    for (UITouch *item in touches) {
        foundation::PlatformPointerEventArgs args;
        args.type = foundation::PlatformPointerEventArgs::EventType::CANCEL;
        args.pointerID = std::size_t(item);
        args.coordinateX = [item locationInView:nil].x * g_nativeScreenScale;
        args.coordinateY = [item locationInView:nil].y * g_nativeScreenScale;

        dispatchHandlers(g_pointerHandlers, args);
    }
}
@end

//--------------------------------------------------------------------------------------------------------------------------------

namespace foundation {
    namespace {
        class FileListTask : public AsyncTask {
        public:
            FileListTask(std::string &&dirPath, util::callback<void(const std::vector<PlatformFileEntry> &)> &&completion) : _path(std::move(dirPath)), _completion(std::move(completion)) {}
            ~FileListTask() {}
            
        public:
            void executeInBackground() override {
                for (auto &entry : std::filesystem::directory_iterator(_path)) {
                    _entries.emplace_back(PlatformFileEntry{ entry.path().generic_string(), entry.is_directory()});
                }
            }
            void executeInMainThread() override {
                _completion(_entries);
            }
            
        private:
            std::string _path;
            std::vector<PlatformFileEntry> _entries;
            util::callback<void(const std::vector<PlatformFileEntry> &)> _completion;
        };
        
        class FileLoadTask : public AsyncTask {
        public:
            FileLoadTask(std::string &&filePath, std::string &&fallbackPath, util::callback<void(ByteDataPtr &&, std::size_t)> &&completion) : _path(std::move(filePath)), _fallbackPath(std::move(fallbackPath)), _size(0), _completion(std::move(completion)) {
                g_statistics.fileLoadTasksCount++;
            }
            ~FileLoadTask() override {
                g_statistics.fileLoadTasksCount--;
            }
            
        public:
            void executeInBackground() override {
                const std::string &path = std::filesystem::is_regular_file(_path) ? _path : _fallbackPath;
                std::fstream fileStream(path, std::ios::binary | std::ios::in | std::ios::ate);

                if (std::filesystem::is_regular_file(path) && fileStream.is_open() && fileStream.good()) {
                    std::size_t fileSize = std::size_t(fileStream.tellg());
                    _data = std::make_unique<unsigned char[]>(fileSize);
                    fileStream.seekg(0);
                    fileStream.read((char *)_data.get(), fileSize);
                    _size = fileSize;
                }
            }
            void executeInMainThread() override {
                _completion(std::move(_data), _size);
            }
            
        private:
            std::string _path;
            std::string _fallbackPath;
            ByteDataPtr _data;
            std::size_t _size;
            util::callback<void(ByteDataPtr &&, std::size_t)> _completion;
        };

        class FileSaveTask : public AsyncTask {
        public:
            FileSaveTask(std::string &&filePath, const std::uint8_t *data, std::size_t size, util::callback<void(bool)> &&completion) : _path(std::move(filePath)), _data(data, data + size), _result(false), _completion(std::move(completion)) {
                g_statistics.fileSaveTasksCount++;
            }
            ~FileSaveTask() override {
                g_statistics.fileSaveTasksCount--;
            }

        public:
            void executeInBackground() override {
                std::error_code error;

                if (_data.empty()) {
                    _result = std::filesystem::remove(_path, error);
                }
                else {
                    std::filesystem::create_directories(std::filesystem::path(_path).parent_path(), error);
                    std::fstream fileStream(_path, std::ios::binary | std::ios::out | std::ios::trunc);

                    if (fileStream.is_open() && fileStream.good()) {
                        fileStream.write((const char *)_data.data(), _data.size());
                        _result = fileStream.good();
                    }
                }
            }
            void executeInMainThread() override {
                _completion(_result);
            }

        private:
            std::string _path;
            std::vector<std::uint8_t> _data;
            bool _result;
            util::callback<void(bool)> _completion;
        };
    }
}

//--------------------------------------------------------------------------------------------------------------------------------

namespace foundation {
    IOSPlatform::IOSPlatform() : _startTime(std::chrono::steady_clock::now()) {
    	@autoreleasepool {
            CGRect frame = UIScreen.mainScreen.bounds;
            g_nativeScreenScale = UIScreen.mainScreen.nativeScale;
            _screenScale = g_nativeScreenScale * 163.0f / REFERENCE_DENSITY;
#if defined(IS_TESTS)
            g_nativeScreenWidth = TESTING_RENDER_WIDTH;
            g_nativeScreenHeight = TESTING_RENDER_HEIGHT;
#else
            g_nativeScreenWidth = frame.size.height * g_nativeScreenScale; // at this time screen orientation isn't applied
            g_nativeScreenHeight = frame.size.width * g_nativeScreenScale;
#endif

            _executableDirectoryPath = [[[NSBundle mainBundle] bundlePath] cStringUsingEncoding:NSUTF8StringEncoding];
            _documentsPath = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject.UTF8String;
        }
    }
    
    IOSPlatform::~IOSPlatform() {
        g_io.notifier.notify_one();
        g_io.thread.join();
        g_worker.notifier.notify_one();
        g_worker.thread.join();
    }
    
    void IOSPlatform::executeAsync(std::unique_ptr<AsyncTask> &&task) {
        backgroundThreadPush(g_worker, std::move(task));
    }
    
    bool IOSPlatform::isAsyncWorkInProgress() const {
        return g_asyncWorkCount != 0;
    }
    
    void IOSPlatform::loadFile(const char *filePath, util::callback<void(ByteDataPtr &&data, std::size_t size)> &&completion) {
        backgroundThreadPush(g_io, std::make_unique<FileLoadTask>(_executableDirectoryPath + "/" + filePath, _documentsPath + "/" + filePath, std::move(completion)));
    }
    void IOSPlatform::saveFile(const char *filePath, const std::uint8_t *data, std::size_t size, util::callback<void(bool)> &&completion) {
        backgroundThreadPush(g_io, std::make_unique<FileSaveTask>(_documentsPath + "/" + filePath, data, data ? size : 0, std::move(completion)));
    }
    
    float IOSPlatform::getScreenWidth() const {
        return g_nativeScreenWidth;
    }
    float IOSPlatform::getScreenHeight() const {
        return g_nativeScreenHeight;
    }
    float IOSPlatform::getScreenScale() const {
#if defined(IS_TESTS)
        return 1.0f;
#else
        return _screenScale;
#endif
    }
    
    void *IOSPlatform::attachNativeRenderingContext(void *context) {
        g_mtkView.device = (__bridge id<MTLDevice>)context;
#if defined(IS_TESTS)
        g_mtkView.framebufferOnly = NO;
        g_mtkView.drawableSize = CGSizeMake(TESTING_RENDER_WIDTH, TESTING_RENDER_HEIGHT);
#endif
        return (__bridge void *)g_mtkView;
    }
    
    void IOSPlatform::showCursor() {}
    void IOSPlatform::hideCursor() {}
    void IOSPlatform::showKeyboard() {}
    void IOSPlatform::hideKeyboard() {}
    void IOSPlatform::sendEditorMsg(const std::string &msg, const std::string &data) {
    
    }
    void IOSPlatform::editorLoopbackMsg(const std::string &msg, const std::string &data) {
        dispatchHandlers(g_editorHandlers, msg, data);
    }
    
    EventHandlerToken IOSPlatform::addEditorEventHandler(util::callback<bool(const std::string &, const std::string &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_editorHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_editorHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    
    EventHandlerToken IOSPlatform::addKeyboardEventHandler(util::callback<bool(const PlatformKeyboardEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_keyboardHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_keyboardHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    
    EventHandlerToken IOSPlatform::addInputEventHandler(util::callback<bool(const char(&utf8char)[4])> &&input, bool setTop) {
        return nullptr;
    }
    
    EventHandlerToken IOSPlatform::addPointerEventHandler(util::callback<bool(const PlatformPointerEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_pointerHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_pointerHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    
    EventHandlerToken IOSPlatform::addGamepadEventHandler(util::callback<bool(const PlatformGamepadEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_gamepadHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_gamepadHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    
    EventHandlerToken IOSPlatform::addResizeHandler(util::callback<void()> &&handler) {
        return nullptr;
    }

    void IOSPlatform::removeEventHandler(EventHandlerToken token) {
        removeHandler(g_pointerHandlers, token);
        removeHandler(g_keyboardHandlers, token);
        removeHandler(g_gamepadHandlers, token);
        removeHandler(g_editorHandlers, token);
    }

    void IOSPlatform::sendPointerEvent(const PlatformPointerEventArgs &args) {
        dispatchHandlers(g_pointerHandlers, args);
    }

    void IOSPlatform::sendKeyboardEvent(const PlatformKeyboardEventArgs &args) {
        if (args.key < Key::_count) {
            dispatchHandlers(g_keyboardHandlers, args);
        }
    }

    void IOSPlatform::setLoop(util::callback<void(float)> &&updateAndDraw) {
        g_updateAndDraw = std::move(updateAndDraw);
    }
    
    void IOSPlatform::exit(int returnCode) {
#if defined(IS_TESTS)
        std::ofstream(_documentsPath + "/exit_code") << returnCode;
#endif
        fflush(stdout);
        _exit(returnCode);
    }
    
    void IOSPlatform::setSuppressOutput(bool info, bool errors) {
        _suppressInfo = info;
        _suppressErrors = errors;
    }

    void IOSPlatform::logMsg(const char *fmt, ...) {
        if (_suppressInfo) {
            return;
        }

        std::lock_guard<std::mutex> guard(_logMutex);
        
        va_list args;
        va_start(args, fmt);
        const std::size_t prefix = util::strstream::mstoa(g_buffer, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _startTime).count());
        vsnprintf(g_buffer + prefix, BUFFER_SIZE - prefix, fmt, args);
        va_end(args);
        
        printf("%s\n", g_buffer);
    }
    
    void IOSPlatform::logError(const char *fmt, ...) {
        if (_suppressErrors) {
            return;
        }

        std::lock_guard<std::mutex> guard(_logMutex);
        
        va_list args;
        va_start(args, fmt);
        const std::size_t prefix = util::strstream::mstoa(g_buffer, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _startTime).count());
        vsnprintf(g_buffer + prefix, BUFFER_SIZE - prefix, fmt, args);
        va_end(args);
        
        printf("%s\n", g_buffer);
    }

    const IOSPlatform::StatInfo& IOSPlatform::getStatistics() const {
        const auto count = [](const auto &list) {
            return std::count_if(list.begin(), list.end(), [](const auto &item) { return item.first != INVALID_EVENT_TOKEN; });
        };
        g_statistics.eventHandlersCount = count(g_editorHandlers) + count(g_pointerHandlers) + count(g_keyboardHandlers) + count(g_gamepadHandlers);
        return g_statistics;
    }
}

namespace foundation {
    std::shared_ptr<PlatformInterface> PlatformInterface::instance() {
        std::shared_ptr<PlatformInterface> result;
        
        if (g_instance.use_count() == 0) {
            g_instance = result = std::make_shared<IOSPlatform>();
        }
        else {
            result = g_instance.lock();
        }
        
        return result;
    }
}

extern "C" void initialize();
extern "C" void deinitialize();

int main(int argc, const char * argv[]) {
    initialize();

    g_io.thread = std::thread(&backgroundThreadLoop, std::ref(g_io));
    g_worker.thread = std::thread(&backgroundThreadLoop, std::ref(g_worker));

    @autoreleasepool {
        char *argv[] = {0};
        UIApplicationMain(0, argv, nil, NSStringFromClass([AppDelegate class]));
    }
    
    deinitialize();
}

#endif // PLATFORM_IOS

