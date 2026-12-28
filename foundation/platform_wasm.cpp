
#ifdef PLATFORM_WASM
#include "platform_wasm.h"

#include <stdarg.h>
#include <algorithm>
#include <cstdio>
#include <list>

#include "thirdparty/tlsf/tlsf.h"

namespace {
    const std::size_t WASM_MEM_PAGE_SIZE = 65536;

    std::atomic<std::uint32_t> g_memoryLock {0};
    std::size_t g_currentMemoryPages;
    std::size_t g_currentMemoryOffset;
    void *g_dynamicMemoryStart;
    
    std::uint32_t g_width;
    std::uint32_t g_height;
    float g_pixelRatio = 1.0f;

    std::size_t g_asyncWorkCount = 0;
    foundation::PlatformInterface::StatInfo g_statistics;
}

void fatal() {
    *(volatile int *)0xffffffff = 0;
}

// Imported from js
extern "C" {
    void js_dbg(const void *ptr0, const void *ptr1, const void *ptr2);
    void js_suppress(bool infos, bool errors);
    void js_log(const std::uint16_t *ptr, int length, bool error);
    void js_exit(int code);
    void js_task(const void *ptr);
    void js_fetch(const void *ptr, int pathLen);
    void js_save(const void *path, int pathLen, const void *data, int dataLen);
    void js_editorMsg(const char *msg, int msglen, const char *data, int datalen);

    double js_time();
}

// Missing part of runtime
extern "C" {
    int __cxa_atexit(void (*func) (void *), void * arg, void * dso_handle) {
        return 0;
    }
    std::size_t strlen(const char *str) {
        const char *s = str;
        while (*s != 0) s++;
        return s - str;
    }
    int strcmp(const char *left, const char *right) {
        for (; *left == *right && *left; left++, right++);
        return *reinterpret_cast<const char *>(left) - *reinterpret_cast<const char *>(right);
    }
    int memcmp(const void *lhs, const void *rhs, std::size_t count) {
        const unsigned char *l = reinterpret_cast<const unsigned char *>(lhs);
        const unsigned char *r = reinterpret_cast<const unsigned char *>(rhs);
        for (; count && *l == *r; count--, l++, r++);
        return count ? *l - *r : 0;
    }
    void *memchr(const void *ptr, int ch, std::size_t count) {
        const unsigned char *mem = reinterpret_cast<const unsigned char *>(ptr);
        while (count--) {
            if (*mem == (unsigned char)ch) {
                return (void *)mem;
            }
            mem++;
        }
        return nullptr;
    }
    int isalpha(int c) {
        return (((unsigned)c | 32) - 'a') < 26;
    }
    int isdigit(int c) {
        return ((unsigned)c - '0') < 10;
    }
    int isgraph(int c) {
        return ((unsigned)c - 0x21) < 0x5e;
    }
    int isalnum(int c) {
        return isalpha(c) || isdigit(c);
    }
}

// Overrides libc++ default which requires libc's stderr
_LIBCPP_BEGIN_NAMESPACE_STD
    void __libcpp_verbose_abort(const char *format, ...) _NOEXCEPT {
        __builtin_trap();
    }
_LIBCPP_END_NAMESPACE_STD
    
// Memory management
extern "C" {
    void *sbrk(intptr_t increment) {
        if (increment == 0) {
            return (void *)(__builtin_wasm_memory_size(0) * WASM_MEM_PAGE_SIZE);
        }
        if (increment < 0) {
            increment = 0;
        }
        
        std::size_t oldOffset = g_currentMemoryOffset;
        g_currentMemoryOffset += increment;
        
        std::size_t incMemoryPages = ((g_currentMemoryOffset + WASM_MEM_PAGE_SIZE - 1) / WASM_MEM_PAGE_SIZE) - g_currentMemoryPages;
        
        if (incMemoryPages) {
            std::size_t oldMemoryPages = __builtin_wasm_memory_grow(0, incMemoryPages);
            
            if (oldMemoryPages == std::size_t(-1)) {
                fatal();
            }
            
            g_currentMemoryPages += incMemoryPages;
        }
        
        return (void *)oldOffset;
    }
    void __init() { // This function is called before global ctors
        g_currentMemoryPages = __builtin_wasm_memory_size(0);
        g_currentMemoryOffset = g_currentMemoryPages * WASM_MEM_PAGE_SIZE;
        g_dynamicMemoryStart = sbrk(WASM_MEM_PAGE_SIZE);
        tlsf::init_memory_pool(WASM_MEM_PAGE_SIZE, g_dynamicMemoryStart);
    }
    void *malloc(size_t size) {
        std::uint32_t expected = 0;
        
        void *result = tlsf::malloc_ex(size, g_dynamicMemoryStart);
        if (result == nullptr) {
            size_t areaSize = WASM_MEM_PAGE_SIZE * (2 * size / WASM_MEM_PAGE_SIZE + 1);
            tlsf::add_new_area(sbrk(areaSize), areaSize, g_dynamicMemoryStart);
            result = tlsf::malloc_ex(size, g_dynamicMemoryStart);
        }
        
        if (result == nullptr) {
            fatal();
        }
        return result;
    }
    void *aligned_alloc(size_t alignment, size_t size) {
        return ::malloc(size);
    }
    void free(void *ptr) {
        if (ptr) {
            tlsf::free_ex(ptr, g_dynamicMemoryStart);
        }
    }
}

namespace {
    std::weak_ptr<foundation::PlatformInterface> g_instance;

    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const std::string &, const std::string &)>>> g_editorHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformPointerEventArgs &)>>> g_pointerHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformKeyboardEventArgs &)>>> g_keyboardHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<bool(const foundation::PlatformGamepadEventArgs &)>>> g_gamepadHandlers;
    std::list<std::pair<foundation::EventHandlerToken, util::callback<void()>>> g_resizeHandlers;

    util::callback<void(float)> g_updateAndDraw;

    foundation::EventHandlerToken g_tokenCounter = reinterpret_cast<foundation::EventHandlerToken>(0x100);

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
}

namespace foundation {
    WASMPlatform::WASMPlatform() : _dataPath("data/"), _startTime(js_time()) {
#if defined(IS_EDITOR)
        _suppressInfo = true;
        js_suppress(true, false);
#endif
    }
    WASMPlatform::~WASMPlatform() {
        
    }
    
    void WASMPlatform::executeAsync(std::unique_ptr<AsyncTask> &&task) {
        g_asyncWorkCount++;
        js_task(task.release());
    }
    
    bool WASMPlatform::isAsyncWorkInProgress() const {
        return g_asyncWorkCount != 0;
    }
    
    void WASMPlatform::loadFile(const char *filePath, util::callback<void(ByteDataPtr &&data, std::size_t size)> &&completion) {
        using cbtype = util::callback<void(ByteDataPtr &&, std::size_t)>;
        const std::string fullPath = _dataPath + filePath;
        const std::size_t len = fullPath.length();
        g_asyncWorkCount++;
        g_statistics.fileLoadTasksCount++;

        std::uint8_t *block = reinterpret_cast<std::uint8_t *>(malloc(sizeof(cbtype) + sizeof(std::uint16_t) * len));
        std::uint16_t *path = reinterpret_cast<std::uint16_t *>(block + sizeof(cbtype));
        
        for (std::size_t i = 0; i < len; i++) {
            path[i] = fullPath[i];
        }
        
        cbtype *cb = reinterpret_cast<cbtype *>(block);
        new (cb) cbtype(std::move(completion));
        
        js_fetch(path, len);

    }
    void WASMPlatform::saveFile(const char *filePath, const std::uint8_t *data, std::size_t size, util::callback<void(bool)> &&completion) {
        using cbtype = util::callback<void(bool)>;
        const std::size_t pathLen = std::strlen(filePath);
        g_asyncWorkCount++;
        g_statistics.fileSaveTasksCount++;
        
        std::uint8_t *block = reinterpret_cast<std::uint8_t *>(malloc(sizeof(cbtype) + sizeof(std::uint16_t) * pathLen));
        std::uint16_t *path = reinterpret_cast<std::uint16_t *>(block + sizeof(cbtype));
        
        for (std::size_t i = 0; i < pathLen; i++) {
            path[i] = filePath[i];
        }
        
        std::uint8_t *fileData = nullptr;
        
        if (data && size) {
            fileData = reinterpret_cast<std::uint8_t *>(malloc(sizeof(std::uint16_t) * size));
            std::memcpy(fileData, data, size);
        }
        
        cbtype *cb = reinterpret_cast<cbtype *>(block);
        new (cb) cbtype(std::move(completion));
        
        js_save(path, pathLen, fileData, size);
    }
    
    float WASMPlatform::getScreenWidth() const {
        return g_width;
    }
    float WASMPlatform::getScreenHeight() const {
        return g_height;
    }
    float WASMPlatform::getScreenScale() const {
#if defined(IS_TESTS)
        return 1.0f;
#else
        return g_pixelRatio * 96.0f / REFERENCE_DENSITY;
#endif
    }
    
    void *WASMPlatform::attachNativeRenderingContext(void *context) {
        return nullptr;
    }
    
    void WASMPlatform::showCursor() {}
    void WASMPlatform::hideCursor() {}
    
    void WASMPlatform::showKeyboard() {}
    void WASMPlatform::hideKeyboard() {}
    
    void WASMPlatform::sendEditorMsg(const std::string &msg, const std::string &data) {
        js_editorMsg(msg.c_str(), msg.length(), data.c_str(), data.length());
    }
    void WASMPlatform::editorLoopbackMsg(const std::string &msg, const std::string &data) {
        dispatchHandlers(g_editorHandlers, msg, data);
    }
    
    EventHandlerToken WASMPlatform::addEditorEventHandler(util::callback<bool(const std::string &, const std::string &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_editorHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_editorHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    EventHandlerToken WASMPlatform::addKeyboardEventHandler(util::callback<bool(const PlatformKeyboardEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_keyboardHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_keyboardHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    EventHandlerToken WASMPlatform::addInputEventHandler(util::callback<bool(const char(&utf8char)[4])> &&input, bool setTop) {
        return nullptr;
    }
    EventHandlerToken WASMPlatform::addPointerEventHandler(util::callback<bool(const PlatformPointerEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_pointerHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_pointerHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    EventHandlerToken WASMPlatform::addGamepadEventHandler(util::callback<bool(const PlatformGamepadEventArgs &)> &&handler, bool setTop) {
        EventHandlerToken token = g_tokenCounter++;
        if (setTop) {
            g_gamepadHandlers.emplace_front(std::make_pair(token, std::move(handler)));
        }
        else {
            g_gamepadHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        }
        return token;
    }
    EventHandlerToken WASMPlatform::addResizeHandler(util::callback<void()> &&handler) {
        EventHandlerToken token = g_tokenCounter++;
        g_resizeHandlers.emplace_back(std::make_pair(token, std::move(handler)));
        return token;
    }

    void WASMPlatform::removeEventHandler(EventHandlerToken token) {
        removeHandler(g_editorHandlers, token);
        removeHandler(g_pointerHandlers, token);
        removeHandler(g_keyboardHandlers, token);
        removeHandler(g_gamepadHandlers, token);
        removeHandler(g_resizeHandlers, token);
    }

    void WASMPlatform::sendPointerEvent(const PlatformPointerEventArgs &args) {
        dispatchHandlers(g_pointerHandlers, args);
    }
    void WASMPlatform::sendKeyboardEvent(const PlatformKeyboardEventArgs &args) {
        if (args.key < Key::_count) {
            dispatchHandlers(g_keyboardHandlers, args);
        }
    }
    
    void WASMPlatform::setLoop(util::callback<void(float)> &&updateAndDraw) {
        g_updateAndDraw = std::move(updateAndDraw);
        sendEditorMsg("engine.refresh", "4");
    }
    
    void WASMPlatform::exit(int returnCode) {
        js_exit(returnCode);
    }

    const WASMPlatform::StatInfo &WASMPlatform::getStatistics() const {
        const auto count = [](const auto &list) {
            return std::count_if(list.begin(), list.end(), [](const auto &item) { return item.first != INVALID_EVENT_TOKEN; });
        };
        g_statistics.eventHandlersCount = count(g_editorHandlers) + count(g_pointerHandlers) + count(g_keyboardHandlers) + count(g_gamepadHandlers) + count(g_resizeHandlers);
        return g_statistics;
    }
    
    void WASMPlatform::setSuppressOutput(bool info, bool errors) {
        _suppressInfo = info;
        _suppressErrors = errors;
        js_suppress(info, errors);
    }
    void WASMPlatform::logMsg(const char *fmt, ...) {
        if (_suppressInfo) {
            return;
        }

        va_list arglist;
        va_start(arglist, fmt);
        _output(false, fmt, arglist);
        va_end(arglist);
    }
    void WASMPlatform::logError(const char *fmt, ...) {
        if (_suppressErrors) {
            return;
        }

        va_list arglist;
        va_start(arglist, fmt);
        _output(true, fmt, arglist);
        va_end(arglist);
    }
    
    void WASMPlatform::_output(bool error, const char *fmt, va_list arglist) {
        auto msgFormat = [](std::uint16_t *output, const char *fmt, va_list arglist) {
            const std::uint16_t *start = output;
            while (*fmt != '\0') {
                if (*fmt == '%') {
                    if (*++fmt == 'p') {
                        const void *p = va_arg(arglist, void *);
                        output += util::strstream::ptow(output, p);
                    }
                    else if (*fmt == 'd') {
                        const std::intptr_t d = va_arg(arglist, std::intptr_t);
                        output += util::strstream::ltow(output, d);
                    }
                    else if (*fmt == 'f') {
                        const double f = va_arg(arglist, double);
                        output += util::strstream::ftow(output, f);
                    }
                    else if (*fmt == 's') {
                        const char *s = va_arg(arglist, const char *);
                        while (*s != 0) {
                            *output++ = *s++;
                        }
                    }
                    else {
                        *output++ = *fmt;
                    }
                }
                else {
                    *output++ = *fmt;
                }
                fmt++;
            }
            *output++ = 0;
            return output - start;
        };
        auto msgLength = [](const char *fmt, va_list arglist) {
            std::size_t result = 0;
            while (*fmt != '\0') {
                if (*fmt == '%') {
                    if (*++fmt == 'p') {
                        va_arg(arglist, void *);
                        result += sizeof(std::size_t);
                    }
                    else if (*fmt == 'd') {
                        va_arg(arglist, std::intptr_t);
                        result += 32;
                    }
                    else if (*fmt == 'f') {
                        va_arg(arglist, double);
                        result += 48;
                    }
                    else if (*fmt == 's') {
                        const char *s = va_arg(arglist, const char *);
                        result += (strlen(s) + 63) & ~std::size_t(63);
                    }
                    else {
                        result++;
                    }
                }
                else {
                    result++;
                }
                fmt++;
            }
            
            return result;
        };
        
        const std::size_t capacity = sizeof("hh:mm:ss.sss - ") + msgLength(fmt, arglist);
        const std::unique_ptr<std::uint16_t[]> logBuffer = std::make_unique<std::uint16_t[]>(capacity);
        const std::size_t prefix = util::strstream::mstoa(logBuffer.get(), std::uint64_t(js_time() - _startTime));
        const std::size_t length = prefix + msgFormat(logBuffer.get() + prefix, fmt, arglist);
        js_log(logBuffer.get(), length - 1, error); // without null-terminator
    }
}

// Exported to JS
extern "C" {
    void updateFrame(float dt) {
        if (g_updateAndDraw) {
            g_updateAndDraw(dt);
        }
        cleanupHandlers(g_editorHandlers, g_pointerHandlers, g_keyboardHandlers, g_gamepadHandlers, g_resizeHandlers);
    }
    void resized(std::uint32_t w, std::uint32_t h, float pixelRatio) {
        g_width = w;
        g_height = h;
        g_pixelRatio = pixelRatio;
        
        for (auto &index : g_resizeHandlers) {
            if (index.first != foundation::INVALID_EVENT_TOKEN) {
                index.second();
            }
        }
    }
    void fileLoaded(std::uint16_t *block, std::size_t pathLen, std::uint8_t *data, std::size_t length) {
        using cbtype = util::callback<void(ByteDataPtr &&, std::size_t)>;
        cbtype *cb = reinterpret_cast<cbtype *>(reinterpret_cast<std::uint8_t *>(block) - sizeof(cbtype));
        cb->operator()(ByteDataPtr(data), length);
        cb->~cbtype();
        ::free(cb);
        g_asyncWorkCount--;
        g_statistics.fileLoadTasksCount--;
    }
    void fileSaved(std::uint16_t *block, std::size_t pathLen, int result) {
        using cbtype = util::callback<void(bool)>;
        cbtype *cb = reinterpret_cast<cbtype *>(reinterpret_cast<std::uint8_t *>(block) - sizeof(cbtype));
        cb->operator()(bool(result));
        cb->~cbtype();
        ::free(cb);
        g_asyncWorkCount--;
        g_statistics.fileSaveTasksCount--;
    }
    void taskExecute(foundation::AsyncTask *ptr) {
        // TODO:
        // Migrate to WASI-SDK (wasm32-wasi-threads)
    }
    void taskComplete(foundation::AsyncTask *ptr) {
        ptr->executeInBackground();
        ptr->executeInMainThread();
        delete ptr;
        g_asyncWorkCount--;
    }
    void editorEvent(const char *msg, std::size_t msglen, const char *data, std::size_t datalen) {
        if (auto p = g_instance.lock()) {
            std::string amsg = std::string(msg, msglen);
            std::string adata = std::string(data, datalen);
            
            dispatchHandlers(g_editorHandlers, amsg, adata);
        }
    }
    void pointerEvent(foundation::PlatformPointerEventArgs::EventType type, std::uint32_t id, float x, float y) {
        if (auto p = g_instance.lock()) {
            foundation::PlatformPointerEventArgs args = {
                .type = type,
                .pointerID = id,
                .coordinateX = x,
                .coordinateY = y
            };
            dispatchHandlers(g_pointerHandlers, args);
        }
    }
    void keyboardEvent(foundation::PlatformKeyboardEventArgs::EventType type, foundation::Key key) {
        if (auto p = g_instance.lock()) {
            foundation::PlatformKeyboardEventArgs args = {
                .type = type,
                .key = key
            };
            dispatchHandlers(g_keyboardHandlers, args);
        }
    }
    void wheelEvent(std::int16_t increment) {
        if (auto p = g_instance.lock()) {
            foundation::PlatformPointerEventArgs args = {
                .type = foundation::PlatformPointerEventArgs::EventType::WHEEL,
                .pointerID = 0,
                .coordinateX = 0.0f,
                .coordinateY = 0.0f
            };
            args.flags.wheel = increment;
            dispatchHandlers(g_pointerHandlers, args);
        }
    }
    void gamepadEvent(std::uint32_t id, foundation::PlatformGamepadEventArgs::EventType type, float lx, float ly, float rx, float ry, std::uint32_t button) {
        if (auto p = g_instance.lock()) {
            foundation::PlatformGamepadEventArgs args = {
                .type = type,
                .gamepadID = id,
                .leftAxis = {lx, ly},
                .rightAxis = {rx, ry}
            };
            bool *buttons[] = {
                &args.left.north, &args.left.east, &args.left.west, &args.left.south,
                &args.right.north, &args.right.east, &args.right.west, &args.right.south
            };
            if (button < std::size(buttons)) {
                *buttons[button] = true;
            }
            dispatchHandlers(g_gamepadHandlers, args);
        }
    }
}

namespace foundation {
    std::shared_ptr<PlatformInterface> PlatformInterface::instance() {
        std::shared_ptr<PlatformInterface> result;
        
        if (g_instance.use_count() == 0) {
            g_instance = result = std::make_shared<WASMPlatform>();
        }
        else {
            result = g_instance.lock();
        }
        
        return result;
    }
}

#endif // PLATFORM_WASM

