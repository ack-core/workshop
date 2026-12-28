
// TODO: screen safe zones

#pragma once
#include "util.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

using ByteDataPtr = std::unique_ptr<std::uint8_t[]>;

namespace foundation {
#if defined(IS_TESTS)
    static const std::uint32_t TESTING_RENDER_WIDTH = 512;
    static const std::uint32_t TESTING_RENDER_HEIGHT = 512;
#endif

    using EventHandlerToken = unsigned char *;
    const EventHandlerToken INVALID_EVENT_TOKEN = nullptr;
    const std::size_t INVALID_POINTER_ID = std::size_t(-1);
    const float GAMEPAD_DEAD_ZONE = 0.15f;
    
    enum class Key : std::uint32_t {
        A = 0, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        NUM0, NUM1, NUM2, NUM3, NUM4, NUM5, NUM6, NUM7, NUM8, NUM9,
        LEFT, RIGHT, UP, DOWN,
        SPACE, ENTER, TAB,
        F1, F2, F3, F4, F5, F6, F7, F8, F9, F10,
        _count
    };

    struct PlatformFileEntry {
        std::string name;
        bool isDirectory = false;
    };
    struct PlatformKeyboardEventArgs {
        enum class EventType : std::uint32_t {
            PRESS,
            RELEASE
        };
        
        EventType type = EventType::PRESS;
        Key key = Key(0xFF);
    };
    struct PlatformPointerEventArgs {
        enum class EventType : std::uint32_t {
            UNKNOWN = 0,
            START,
            MOVE,
            HOVER,
            FINISH,
            WHEEL,
            CANCEL
        };
        
        EventType type = EventType::UNKNOWN;
        std::size_t pointerID = INVALID_POINTER_ID;
        mutable float coordinateX = 0.0f;
        mutable float coordinateY = 0.0f;
        
        struct {
            std::int32_t wheel : 16;
            std::uint32_t isLeftButton : 1;
            std::uint32_t isRightButton : 1;
        }
        flags;
    };
    struct PlatformGamepadEventArgs {
        enum class EventType : std::uint32_t {
            AXIS,
            PRESSED,
            RELEASED,
            MENU
        };
        struct Buttons {
            bool north = false;
            bool east = false;
            bool west = false;
            bool south = false;
        };

        EventType type = EventType::AXIS;
        std::size_t gamepadID = 0;
        math::vector2f leftAxis = 0.0f;  // [-1, 1], y is up
        math::vector2f rightAxis = 0.0f;
        Buttons left;  // d-pad
        Buttons right; // face buttons
    };
    
    // Classes to control asynchronous work
    //
    class AsyncTask {
    public:
        virtual void executeInBackground() = 0;
        virtual void executeInMainThread() = 0;
        
    public:
        virtual ~AsyncTask() = default;
    };
    
    template<typename Context> class CommonAsyncTask : public Context, public AsyncTask {
    public:
        CommonAsyncTask(util::callback<void(Context &context)> &&background, util::callback<void(Context &context)> &&main) : _background(std::move(background)), _main(std::move(main)) {}
        ~CommonAsyncTask() override {}
        
        void executeInBackground() override { _background(*this); }
        void executeInMainThread() override { _main(*this); }
        
    private:
        util::callback<void(Context &context)> _background;
        util::callback<void(Context &context)> _main;
    };
    
    // Interface provides low-level core methods
    //
    class PlatformInterface {
    public:
        // Gets or creates an instance. There can be only one instance
        //
        static std::shared_ptr<PlatformInterface> instance();

        static constexpr float REFERENCE_DENSITY = 160.0f;
        struct StatInfo {
            std::size_t eventHandlersCount = 0;
            std::size_t fileLoadTasksCount = 0;
            std::size_t fileSaveTasksCount = 0;
        };

    public:
        // Execute task in Working Thread
        // @task     - task to be executed
        virtual void executeAsync(std::unique_ptr<AsyncTask> &&task) = 0;

        // Check if some async work is still in progress
        virtual bool isAsyncWorkInProgress() const = 0;
        
        // Loads file to memory. First looks into read-only (distribution) directory, then into writable
        // @filePath - file path. Example: "data/map1/test.png"
        // @return   - data != nullptr and size != 0 if file opened successfully.
        // @completion called from the main thread
        //
        virtual void loadFile(const char *filePath, util::callback<void(ByteDataPtr &&data, std::size_t size)> &&completion) = 0;
        
        // Save file in resources or writable directory. Usable in editors. If data is nullptr and size is 0 then file is deleted
        // @return   - true if file saved successfully.
        // @completion called from the main thread
        //
        virtual void saveFile(const char *filePath, const std::uint8_t *data, std::size_t size, util::callback<void(bool)> &&completion) = 0;
        
        // Returns native screen size in pixels
        //
        virtual float getScreenWidth() const = 0;
        virtual float getScreenHeight() const = 0;

        // Returns screen pixels per inch / REFERENCE_DENSITY
        //
        virtual float getScreenScale() const = 0;

        // Connecting render with native window. Used by RenderingInterface implementation. Must be called before run()
        // @context  - platform-dependent handle (ID3D11Device * for windows, EAGLContext * for gles, etc)
        // @return   - platform-dependent result (IDXGISwapChain * for windows)
        //
        virtual void *attachNativeRenderingContext(void *context) = 0;
        
        // Show/hide mouse pointer if supported
        virtual void showCursor() = 0;
        virtual void hideCursor() = 0;
        
        // Show/hide keyboard if supported
        virtual void showKeyboard() = 0;
        virtual void hideKeyboard() = 0;
        
        virtual void sendEditorMsg(const std::string &msg, const std::string &data) = 0;
        virtual void editorLoopbackMsg(const std::string &msg, const std::string &data) = 0;
        
        // Set handlers for editors
        // @setTop - the hander will be set at the top of the queue. So it fires first
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addEditorEventHandler(util::callback<bool(const std::string &, const std::string &)> &&handler, bool setTop = false) = 0;
        
        // Set handlers for keyboard
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addKeyboardEventHandler(util::callback<bool(const foundation::PlatformKeyboardEventArgs &)> &&handler, bool setTop = false) = 0;
        
        // Set handlers for User's input (virtual keyboard)
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addInputEventHandler(util::callback<bool(const char(&utf8char)[4])> &&input, bool setTop = false) = 0;
        
        // Set handlers for PC mouse or touch
        // coordinateX/coordinateY of PlatformPointerEventArgs struct can be replaced on PC with user's value (PlatformInterface will set new pointer coordinates)
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addPointerEventHandler(util::callback<bool(const foundation::PlatformPointerEventArgs &)> &&handler, bool setTop = false) = 0;
        
        // Set handlers for gamepad
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addGamepadEventHandler(util::callback<bool(const foundation::PlatformGamepadEventArgs &)> &&handler, bool setTop = false) = 0;
        
        // Set handlers for window resize
        // @return nullptr if not supported
        //
        virtual EventHandlerToken addResizeHandler(util::callback<void()> &&handler) = 0;

        // Remove handlers of any type
        //
        virtual void removeEventHandler(EventHandlerToken token) = 0;

        // Simulate user's input. Goes through the native event queue if platform allows, otherwise calls handlers directly
        // On PC: START/MOVE/FINISH use left button if isRightButton is not set, MOVE without buttons is HOVER. Non-zero pointerID is sent to handlers as is
        //
        virtual void sendPointerEvent(const foundation::PlatformPointerEventArgs &args) = 0;
        virtual void sendKeyboardEvent(const foundation::PlatformKeyboardEventArgs& args) = 0;

        // Start platform update cycle
        // This method blocks execution until application exited
        // Argument of @updateAndDraw is delta time in seconds
        //
        virtual void setLoop(util::callback<void(float)> &&updateAndDraw) = 0;

        // Breaks platform update cycle and exits the app
        //
        virtual void exit(int returnCode) = 0;

        // Suppress logMsg/logError and file operations output. Usable in tests
        //
        virtual void setSuppressOutput(bool info, bool errors) = 0;

        virtual void logMsg(const char* fmt, ...) = 0;
        virtual void logError(const char* fmt, ...) = 0;

        // Returns counters usable in statistics and testing
        //
        virtual const StatInfo &getStatistics() const = 0;

    public:
        virtual ~PlatformInterface() = default;
    };
    
    using PlatformInterfacePtr = std::shared_ptr<PlatformInterface>;
}
