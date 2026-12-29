
#include "runner.h"
#include <atomic>

namespace test {
    bool platform_uniquty_test(const API &api) {
        EXPECT_EQ(api.platform.get(), foundation::PlatformInterface::instance().get());
        return true;
    }
    bool platform_screen_scale_test(const API &api) {
        EXPECT_LT(0.0f, api.platform->getScreenScale());
        return true;
    }
    bool platform_keyboard_event_handlers_test(const API &api) {
        using Args = foundation::PlatformKeyboardEventArgs;
        std::string calls;
        bool consume = false;

        const foundation::EventHandlerToken first = api.platform->addKeyboardEventHandler([&](const Args &args) {
            calls += args.type == Args::EventType::PRESS ? "1P" : "1R";
            calls += args.key == foundation::Key::K ? "K" : "?";
            return false;
        }, true);
        const foundation::EventHandlerToken second = api.platform->addKeyboardEventHandler([&](const Args &args) {
            calls += "2";
            return consume;
        }, true);

        EXPECT_NOT_EQ(first, foundation::INVALID_EVENT_TOKEN);
        EXPECT_NOT_EQ(second, foundation::INVALID_EVENT_TOKEN);

        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::K });
        EXPECT_EQ(calls, "21PK");

        calls.clear();
        consume = true;
        api.platform->sendKeyboardEvent(Args { Args::EventType::RELEASE, foundation::Key::K });
        EXPECT_EQ(calls, "2");

        calls.clear();
        api.platform->removeEventHandler(second);
        api.platform->sendKeyboardEvent(Args { Args::EventType::RELEASE, foundation::Key::K });
        EXPECT_EQ(calls, "1RK");

        calls.clear();
        api.platform->removeEventHandler(first);
        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::K });
        EXPECT_TRUE(calls.empty());
        return true;
    }
    bool platform_keyboard_all_keys_roundtrip_test(const API &api) {
        using Args = foundation::PlatformKeyboardEventArgs;
        std::vector<Args> events;

        const foundation::EventHandlerToken token = api.platform->addKeyboardEventHandler([&](const Args &args) {
            events.emplace_back(args);
            return true;
        }, true);

        for (std::uint32_t i = 0; i < std::uint32_t(foundation::Key::_count); i++) {
            for (Args::EventType type : { Args::EventType::PRESS, Args::EventType::RELEASE }) {
                events.clear();
                api.platform->sendKeyboardEvent(Args { type, foundation::Key(i) });
                EXPECT_EQ(events.size(), 1);
                EXPECT_EQ(std::uint32_t(events[0].key), i);
                EXPECT_TRUE(events[0].type == type);
            }
        }

        events.clear();
        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::_count });
        EXPECT_TRUE(events.empty());
        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key(0xFF) });
        EXPECT_TRUE(events.empty());

        api.platform->removeEventHandler(token);
        return true;
    }
    bool platform_pointer_event_handlers_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        std::string calls;
        bool consume = false;

        const foundation::EventHandlerToken first = api.platform->addPointerEventHandler([&](const Args &args) {
            calls += "1";
            calls += args.type == Args::EventType::START ? "S" : args.type == Args::EventType::MOVE ? "M" : args.type == Args::EventType::FINISH ? "F" : "?";
            calls += args.pointerID == 0 ? "0" : "?";
            calls += args.coordinateX == 10.0f && args.coordinateY == 20.0f ? "C" : "?";
            calls += args.flags.isLeftButton ? "L" : "";
            calls += args.flags.isRightButton ? "R" : "";
            return false;
        }, true);
        const foundation::EventHandlerToken second = api.platform->addPointerEventHandler([&](const Args &args) {
            calls += "2";
            return consume;
        }, true);

        EXPECT_NOT_EQ(first, foundation::INVALID_EVENT_TOKEN);
        EXPECT_NOT_EQ(second, foundation::INVALID_EVENT_TOKEN);

        Args args {};
        args.pointerID = 0;
        args.coordinateX = 10.0f;
        args.coordinateY = 20.0f;
        args.type = Args::EventType::START;
        args.flags.isLeftButton = 1;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "21S0CL");

        calls.clear();
        args.type = Args::EventType::MOVE;
        args.flags.isLeftButton = 0;
        args.flags.isRightButton = 1;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "21M0CR");

        calls.clear();
        consume = true;
        args.type = Args::EventType::FINISH;
        args.flags.isRightButton = 0;
        args.flags.isLeftButton = 1;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "2");

        calls.clear();
        api.platform->removeEventHandler(second);
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "1F0CL");

        calls.clear();
        api.platform->removeEventHandler(first);
        api.platform->sendPointerEvent(args);
        EXPECT_TRUE(calls.empty());
        return true;
    }
    bool platform_pointer_coordinates_override_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        float receivedX = 0.0f;
        float receivedY = 0.0f;

        const foundation::EventHandlerToken receiver = api.platform->addPointerEventHandler([&](const Args &args) {
            receivedX = args.coordinateX;
            receivedY = args.coordinateY;
            return false;
        }, true);
        const foundation::EventHandlerToken overrider = api.platform->addPointerEventHandler([&](const Args &args) {
            args.coordinateX = 30.0f;
            args.coordinateY = 40.0f;
            return false;
        }, true);

        Args args {};
        args.type = Args::EventType::START;
        args.coordinateX = 10.0f;
        args.coordinateY = 20.0f;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(receivedX, 30.0f);
        EXPECT_EQ(receivedY, 40.0f);

        api.platform->removeEventHandler(overrider);
        args.coordinateX = 10.0f;
        args.coordinateY = 20.0f;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(receivedX, 10.0f);
        EXPECT_EQ(receivedY, 20.0f);

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_pointer_hover_wheel_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        Args received {};

        const foundation::EventHandlerToken receiver = api.platform->addPointerEventHandler([&](const Args &args) {
            received = args;
            return false;
        }, true);

        Args args {};
        args.type = Args::EventType::HOVER;
        args.coordinateX = 10.0f;
        args.coordinateY = 20.0f;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(received.type, Args::EventType::HOVER);
        EXPECT_EQ(received.coordinateX, 10.0f);
        EXPECT_EQ(received.coordinateY, 20.0f);
        EXPECT_EQ(received.flags.isLeftButton, 0u);
        EXPECT_EQ(received.flags.isRightButton, 0u);

        args.type = Args::EventType::WHEEL;
        args.coordinateX = 30.0f;
        args.coordinateY = 40.0f;
        args.flags.wheel = 1;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(received.type, Args::EventType::WHEEL);
        EXPECT_EQ(received.coordinateX, 30.0f);
        EXPECT_EQ(received.coordinateY, 40.0f);
        EXPECT_LT(0, received.flags.wheel);

        args.flags.wheel = -1;
        api.platform->sendPointerEvent(args);
        EXPECT_LT(received.flags.wheel, 0);

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_pointer_cancel_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        std::string calls;
        Args received {};

        const foundation::EventHandlerToken first = api.platform->addPointerEventHandler([&](const Args &args) {
            calls += "1";
            return false;
        }, true);
        const foundation::EventHandlerToken second = api.platform->addPointerEventHandler([&](const Args &args) {
            calls += "2";
            received = args;
            return true;
        }, true);

        Args args {};
        args.type = Args::EventType::CANCEL;
        args.pointerID = 0;
        args.coordinateX = 10.0f;
        args.coordinateY = 20.0f;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "2");
        EXPECT_EQ(received.type, Args::EventType::CANCEL);
        EXPECT_EQ(received.pointerID, 0u);
        EXPECT_EQ(received.coordinateX, 10.0f);
        EXPECT_EQ(received.coordinateY, 20.0f);

        calls.clear();
        api.platform->removeEventHandler(second);
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "1");

        api.platform->removeEventHandler(first);
        return true;
    }
    bool platform_pointer_buttons_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        Args received {};

        const foundation::EventHandlerToken receiver = api.platform->addPointerEventHandler([&](const Args &args) {
            received = args;
            return false;
        }, true);

        for (Args::EventType type : { Args::EventType::START, Args::EventType::MOVE, Args::EventType::FINISH }) {
            Args args {};
            args.type = type;
            args.flags.isLeftButton = 1;
            api.platform->sendPointerEvent(args);
            EXPECT_EQ(received.type, type);
            EXPECT_EQ(received.flags.isLeftButton, 1u);
            EXPECT_EQ(received.flags.isRightButton, 0u);

            args.flags.isLeftButton = 0;
            args.flags.isRightButton = 1;
            api.platform->sendPointerEvent(args);
            EXPECT_EQ(received.type, type);
            EXPECT_EQ(received.flags.isLeftButton, 0u);
            EXPECT_EQ(received.flags.isRightButton, 1u);
        }

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_pointer_window_edges_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        Args received {};

        const foundation::EventHandlerToken receiver = api.platform->addPointerEventHandler([&](const Args &args) {
            received = args;
            return false;
        }, true);

        Args args {};
        args.type = Args::EventType::START;
        args.pointerID = 0;
        args.flags.isLeftButton = 1;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(received.pointerID, 0u);
        EXPECT_EQ(received.coordinateX, 0.0f);
        EXPECT_EQ(received.coordinateY, 0.0f);

        args.type = Args::EventType::FINISH;
        args.coordinateX = float(foundation::TESTING_RENDER_WIDTH - 1);
        args.coordinateY = float(foundation::TESTING_RENDER_HEIGHT - 1);
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(received.pointerID, 0u);
        EXPECT_EQ(received.coordinateX, float(foundation::TESTING_RENDER_WIDTH - 1));
        EXPECT_EQ(received.coordinateY, float(foundation::TESTING_RENDER_HEIGHT - 1));

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_screen_size_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        const float width = api.platform->getScreenWidth();
        const float height = api.platform->getScreenHeight();
        EXPECT_EQ(width, float(foundation::TESTING_RENDER_WIDTH));
        EXPECT_EQ(height, float(foundation::TESTING_RENDER_HEIGHT));

        const foundation::EventHandlerToken resize = api.platform->addResizeHandler([] {});
        EXPECT_EQ(api.platform->getScreenWidth(), width);
        EXPECT_EQ(api.platform->getScreenHeight(), height);
        api.platform->removeEventHandler(resize);
        EXPECT_EQ(api.platform->getScreenWidth(), width);
        EXPECT_EQ(api.platform->getScreenHeight(), height);

        std::vector<Args> received;
        const foundation::EventHandlerToken receiver = api.platform->addPointerEventHandler([&](const Args &args) {
            received.emplace_back(args);
            return false;
        }, true);

        for (const auto &point : { std::make_pair(width - 1.0f, height - 1.0f), std::make_pair(width / 2.0f, height / 2.0f) }) {
            received.clear();
            for (Args::EventType type : { Args::EventType::START, Args::EventType::FINISH }) {
                Args args {};
                args.type = type;
                args.coordinateX = point.first;
                args.coordinateY = point.second;
                api.platform->sendPointerEvent(args);
            }
            EXPECT_EQ(received.size(), 2);
            EXPECT_EQ(received[0].type, Args::EventType::START);
            EXPECT_EQ(received[1].type, Args::EventType::FINISH);
            for (const Args &args : received) {
                EXPECT_EQ(args.coordinateX, point.first);
                EXPECT_EQ(args.coordinateY, point.second);
            }
        }

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_editor_event_handlers_test(const API &api) {
        std::string calls;
        bool consume = false;

        const foundation::EventHandlerToken first = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &data) {
            calls += "1" + msg + data;
            return false;
        });
        const foundation::EventHandlerToken second = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &data) {
            calls += "2" + msg + data;
            return consume;
        }, true);

        EXPECT_NOT_EQ(first, foundation::INVALID_EVENT_TOKEN);
        EXPECT_NOT_EQ(second, foundation::INVALID_EVENT_TOKEN);

        api.platform->editorLoopbackMsg("m", "d");
        EXPECT_EQ(calls, "2md1md");

        calls.clear();
        consume = true;
        api.platform->editorLoopbackMsg("m", "d");
        EXPECT_EQ(calls, "2md");

        calls.clear();
        api.platform->removeEventHandler(second);
        api.platform->editorLoopbackMsg("x", "y");
        EXPECT_EQ(calls, "1xy");

        calls.clear();
        api.platform->removeEventHandler(first);
        api.platform->editorLoopbackMsg("m", "d");
        EXPECT_TRUE(calls.empty());
        return true;
    }
    bool platform_editor_loopback_payload_test(const API &api) {
        std::string receivedMsg, receivedData;
        const foundation::EventHandlerToken receiver = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &data) {
            receivedMsg = msg;
            receivedData = data;
            return false;
        }, true);

        receivedMsg = receivedData = "x";
        api.platform->editorLoopbackMsg("", "");
        EXPECT_TRUE(receivedMsg.empty());
        EXPECT_TRUE(receivedData.empty());

        const std::string payloads[] = {
            std::string(64 * 1024, 'a'),
            std::string("a\0b\0\0c", 6),
            "\xD0\x9F\xD1\x80\xD0\xB8\xE2\x82\xAC\xF0\x9F\x98\x80",
            "{\"key\": \"va\\\"lue\",\n\t\"path\": \"C:\\\\dir\\\\\"}\r\n",
        };
        for (const std::string &payload : payloads) {
            api.platform->editorLoopbackMsg(payload, payload);
            EXPECT_EQ(receivedMsg.size(), payload.size());
            EXPECT_EQ(receivedData.size(), payload.size());
            EXPECT_TRUE(receivedMsg == payload);
            EXPECT_TRUE(receivedData == payload);
        }

        api.platform->removeEventHandler(receiver);
        return true;
    }
    bool platform_editor_loopback_reentry_test(const API &api) {
        std::string calls;
        bool consumeNested = false;

        const foundation::EventHandlerToken c = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &) {
            calls += "C" + msg;
            return false;
        }, true);
        const foundation::EventHandlerToken b = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &) {
            calls += "B" + msg;
            return consumeNested && msg == "n";
        }, true);
        const foundation::EventHandlerToken a = api.platform->addEditorEventHandler([&](const std::string &msg, const std::string &) {
            calls += "A" + msg;
            if (msg == "x") {
                api.platform->editorLoopbackMsg("n", "");
            }
            return false;
        }, true);

        api.platform->editorLoopbackMsg("x", "");
        EXPECT_EQ(calls, "AxAnBnCnBxCx");

        calls.clear();
        consumeNested = true;
        api.platform->editorLoopbackMsg("x", "");
        EXPECT_EQ(calls, "AxAnBnBxCx");

        api.platform->removeEventHandler(a);
        api.platform->removeEventHandler(b);
        api.platform->removeEventHandler(c);
        return true;
    }
    bool platform_handlers_bottom_order_test(const API &api) {
        using Args = foundation::PlatformKeyboardEventArgs;
        std::string calls;
        bool consume = false;

        const foundation::EventHandlerToken existing = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "E";
            return consume;
        }, true);
        const foundation::EventHandlerToken first = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "1";
            return false;
        });
        const foundation::EventHandlerToken second = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "2";
            return false;
        }, false);

        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::K });
        EXPECT_EQ(calls, "E12");

        calls.clear();
        consume = true;
        api.platform->sendKeyboardEvent(Args { Args::EventType::RELEASE, foundation::Key::K });
        EXPECT_EQ(calls, "E");

        api.platform->removeEventHandler(existing);
        api.platform->removeEventHandler(first);
        api.platform->removeEventHandler(second);
        return true;
    }
    bool platform_event_handlers_count_test(const API &api) {
        const std::size_t initial = api.platform->getStatistics().eventHandlersCount;
        const foundation::EventHandlerToken tokens[] = {
            api.platform->addKeyboardEventHandler([](const foundation::PlatformKeyboardEventArgs &) { return false; }),
            api.platform->addPointerEventHandler([](const foundation::PlatformPointerEventArgs &) { return false; }),
            api.platform->addEditorEventHandler([](const std::string &, const std::string &) { return false; }),
            api.platform->addInputEventHandler([](const char(&)[4]) { return false; }),
            api.platform->addGamepadEventHandler([](const foundation::PlatformGamepadEventArgs &) { return false; }),
            api.platform->addResizeHandler([] {}),
        };
        std::size_t expected = initial;
        for (foundation::EventHandlerToken token : tokens) {
            expected += token != foundation::INVALID_EVENT_TOKEN ? 1 : 0;
        }

        EXPECT_LT(initial + 2, expected);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, expected);

        for (foundation::EventHandlerToken token : tokens) {
            api.platform->removeEventHandler(token);
        }
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, initial);
        return true;
    }
    bool platform_remove_handler_during_dispatch_test(const API &api) {
        using Args = foundation::PlatformKeyboardEventArgs;
        std::string calls;
        foundation::EventHandlerToken last, victim, remover, oneShot;

        last = api.platform->addKeyboardEventHandler([&](const Args &) { calls += "L"; return false; }, true);
        victim = api.platform->addKeyboardEventHandler([&](const Args &) { calls += "V"; return false; }, true);
        remover = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "R";
            api.platform->removeEventHandler(victim);
            return false;
        }, true);
        oneShot = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "O";
            api.platform->removeEventHandler(oneShot);
            return false;
        }, true);

        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::K });
        EXPECT_EQ(calls, "ORL");

        calls.clear();
        api.platform->sendKeyboardEvent(Args { Args::EventType::RELEASE, foundation::Key::K });
        EXPECT_EQ(calls, "RL");

        api.platform->removeEventHandler(remover);
        api.platform->removeEventHandler(last);
        return true;
    }
    bool platform_remove_pointer_editor_handler_during_dispatch_test(const API &api) {
        using Args = foundation::PlatformPointerEventArgs;
        std::string calls;
        foundation::EventHandlerToken pointerLast, pointerOneShot, editorVictim, editorRemover;

        pointerLast = api.platform->addPointerEventHandler([&](const Args &) { calls += "L"; return false; }, true);
        pointerOneShot = api.platform->addPointerEventHandler([&](const Args &) {
            calls += "O";
            api.platform->removeEventHandler(pointerOneShot);
            return false;
        }, true);
        editorVictim = api.platform->addEditorEventHandler([&](const std::string &, const std::string &) { calls += "V"; return false; }, true);
        editorRemover = api.platform->addEditorEventHandler([&](const std::string &, const std::string &) {
            calls += "R";
            api.platform->removeEventHandler(editorVictim);
            return false;
        }, true);

        Args args {};
        args.type = Args::EventType::START;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "OL");

        calls.clear();
        args.type = Args::EventType::FINISH;
        api.platform->sendPointerEvent(args);
        EXPECT_EQ(calls, "L");

        calls.clear();
        api.platform->editorLoopbackMsg("m", "d");
        EXPECT_EQ(calls, "R");

        calls.clear();
        api.platform->editorLoopbackMsg("m", "d");
        EXPECT_EQ(calls, "R");

        api.platform->removeEventHandler(pointerLast);
        api.platform->removeEventHandler(editorRemover);
        return true;
    }
    bool platform_handler_tokens_test(const API &api) {
        std::string calls;
        const std::size_t initial = api.platform->getStatistics().eventHandlersCount;
        const foundation::EventHandlerToken keyboard = api.platform->addKeyboardEventHandler([&](const foundation::PlatformKeyboardEventArgs &) { calls += "K"; return false; }, true);
        const foundation::EventHandlerToken pointer = api.platform->addPointerEventHandler([&](const foundation::PlatformPointerEventArgs &) { calls += "P"; return false; }, true);
        const foundation::EventHandlerToken editor = api.platform->addEditorEventHandler([&](const std::string &, const std::string &) { calls += "E"; return false; }, true);
        const foundation::EventHandlerToken resize = api.platform->addResizeHandler([] {});
        const std::size_t added = api.platform->getStatistics().eventHandlersCount;

        EXPECT_NOT_EQ(keyboard, pointer);
        EXPECT_NOT_EQ(keyboard, editor);
        EXPECT_NOT_EQ(keyboard, resize);
        EXPECT_NOT_EQ(pointer, editor);
        EXPECT_NOT_EQ(pointer, resize);
        EXPECT_NOT_EQ(editor, resize);

        foundation::PlatformPointerEventArgs pointerArgs {};
        pointerArgs.type = foundation::PlatformPointerEventArgs::EventType::START;
        const auto sendAll = [&] {
            calls.clear();
            api.platform->sendKeyboardEvent(foundation::PlatformKeyboardEventArgs { foundation::PlatformKeyboardEventArgs::EventType::PRESS, foundation::Key::K });
            api.platform->sendPointerEvent(pointerArgs);
            api.platform->editorLoopbackMsg("m", "d");
        };

        api.platform->removeEventHandler(foundation::INVALID_EVENT_TOKEN);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, added);
        sendAll();
        EXPECT_EQ(calls, "KPE");

        api.platform->removeEventHandler(keyboard);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, added - 1);
        sendAll();
        EXPECT_EQ(calls, "PE");

        api.platform->removeEventHandler(keyboard);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, added - 1);
        sendAll();
        EXPECT_EQ(calls, "PE");

        calls.clear();
        api.platform->sendEditorMsg("test.unknown", "d");
        EXPECT_TRUE(calls.empty());

        api.platform->removeEventHandler(pointer);
        api.platform->removeEventHandler(editor);
        api.platform->removeEventHandler(resize);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, initial);
        return true;
    }
    bool platform_add_handler_during_dispatch_test(const API &api) {
        using Args = foundation::PlatformKeyboardEventArgs;
        std::string calls;
        foundation::EventHandlerToken added = foundation::INVALID_EVENT_TOKEN;

        const foundation::EventHandlerToken adder = api.platform->addKeyboardEventHandler([&](const Args &) {
            calls += "A";
            if (added == foundation::INVALID_EVENT_TOKEN) {
                added = api.platform->addKeyboardEventHandler([&](const Args &) { calls += "N"; return false; }, true);
            }
            return false;
        }, true);
        const std::size_t initial = api.platform->getStatistics().eventHandlersCount;

        api.platform->sendKeyboardEvent(Args { Args::EventType::PRESS, foundation::Key::K });
        EXPECT_EQ(calls, "A");
        EXPECT_NOT_EQ(added, foundation::INVALID_EVENT_TOKEN);
        EXPECT_EQ(api.platform->getStatistics().eventHandlersCount, initial + 1);

        calls.clear();
        api.platform->sendKeyboardEvent(Args { Args::EventType::RELEASE, foundation::Key::K });
        EXPECT_EQ(calls, "NA");

        api.platform->removeEventHandler(added);
        api.platform->removeEventHandler(adder);
        return true;
    }
}

namespace test {
    class platform_file_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.platform->loadFile("platform_tests/file_5.txt", [this](ByteDataPtr &&data, std::size_t size) {
                if (data) {
                    _content.assign(reinterpret_cast<const char *>(data.get()), size);
                }
            });
            _loadTasksCount = api.platform->getStatistics().fileLoadTasksCount;
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_loadTasksCount, 1);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_EQ(_content.size(), 5);
            EXPECT_EQ(_content, "test5");
            return true;
        }

    private:
        std::size_t _loadTasksCount = 0;
        std::string _content;
    };
}

namespace test {
    class platform_file_save_and_loading_chain_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_save_and_loading_chain_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const char *content = "write-read";
            api.platform->saveFile("platform_tests/file_saved.txt", reinterpret_cast<const std::uint8_t *>(content), 10, [this, platform = api.platform](bool result) {
                _saved = result;
                platform->loadFile("platform_tests/file_saved.txt", [this](ByteDataPtr &&data, std::size_t size) {
                    if (data) {
                        _content.assign(reinterpret_cast<const char *>(data.get()), size);
                    }
                });
            });
            _saveTasksCount = api.platform->getStatistics().fileSaveTasksCount;
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_saveTasksCount, 1);
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_TRUE(_saved);
            EXPECT_EQ(_content.size(), 10);
            EXPECT_EQ(_content, "write-read");
            return true;
        }

    private:
        std::size_t _saveTasksCount = 0;
        bool _saved = false;
        std::string _content;
    };
}

namespace test {
    class platform_file_overwrite_and_multiple_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_overwrite_and_multiple_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const char *first = "first-content";
            api.platform->saveFile("platform_tests/file_saved.txt", reinterpret_cast<const std::uint8_t *>(first), 13, [this, platform = api.platform](bool) {
                const char *second = "second";
                platform->saveFile("platform_tests/file_saved.txt", reinterpret_cast<const std::uint8_t *>(second), 6, [this, platform](bool result) {
                    _saved = result;
                    for (std::size_t i = 0; i < 3; i++) {
                        platform->loadFile("platform_tests/file_saved.txt", [this](ByteDataPtr &&data, std::size_t size) {
                            _loaded.emplace_back(std::move(data), size);
                        });
                    }
                    _loadTasksCount = platform->getStatistics().fileLoadTasksCount;
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_saved);
            EXPECT_EQ(_loadTasksCount, 3);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_EQ(_loaded.size(), 3);
            for (const auto &[data, size] : _loaded) {
                EXPECT_EQ(size, 6);
                EXPECT_EQ(std::string(reinterpret_cast<const char *>(data.get()), size), "second");
            }
            EXPECT_NOT_EQ(_loaded[0].first.get(), _loaded[1].first.get());
            EXPECT_NOT_EQ(_loaded[1].first.get(), _loaded[2].first.get());
            EXPECT_NOT_EQ(_loaded[0].first.get(), _loaded[2].first.get());
            return true;
        }

    private:
        bool _saved = false;
        std::size_t _loadTasksCount = 0;
        std::vector<std::pair<ByteDataPtr, std::size_t>> _loaded;
    };
}

namespace test {
    class platform_file_delete_and_loading_fail_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_delete_and_loading_fail_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            api.platform->saveFile("platform_tests/file_saved.txt", nullptr, 0, [this, platform = api.platform](bool result) {
                _deleted = result;
                platform->loadFile("platform_tests/file_saved.txt", [this](ByteDataPtr &&data, std::size_t size) {
                    _loaded = true;
                    _failed = data == nullptr && size == 0;
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_TRUE(_deleted);
            EXPECT_TRUE(_loaded);
            EXPECT_TRUE(_failed);
            return true;
        }

    private:
        bool _deleted = false;
        bool _loaded = false;
        bool _failed = false;
    };
}

namespace test {
    class platform_file_binary_nested_save_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_binary_nested_save_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            for (std::size_t i = 0; i < 256; i++) {
                _binary[i] = std::uint8_t(i);
            }
            api.platform->saveFile(PATH, _binary, 256, [this, platform = api.platform](bool result) {
                _savedBinary = result;
                platform->loadFile(PATH, [this, platform](ByteDataPtr &&data, std::size_t size) {
                    _loadedBinary.assign(data.get(), data.get() + size);
                    platform->saveFile(PATH, _binary + 7, 1, [this, platform](bool result) {
                        _savedSingle = result;
                        platform->loadFile(PATH, [this, platform](ByteDataPtr &&data, std::size_t size) {
                            _loadedSingle.assign(data.get(), data.get() + size);
                            platform->saveFile(PATH, nullptr, 0, [this, platform](bool result) {
                                _deleted = result;
                                platform->saveFile(PATH, nullptr, 0, [this](bool result) {
                                    _deletedMissing = result;
                                    _completed = true;
                                });
                            });
                        });
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_completed);
            EXPECT_TRUE(_savedBinary);
            EXPECT_EQ(_loadedBinary.size(), 256);
            EXPECT_TRUE(std::equal(_loadedBinary.begin(), _loadedBinary.end(), _binary));
            EXPECT_TRUE(_savedSingle);
            EXPECT_EQ(_loadedSingle.size(), 1);
            EXPECT_EQ(_loadedSingle[0], 7);
            EXPECT_TRUE(_deleted);
            EXPECT_FALSE(_deletedMissing);
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            return true;
        }

    private:
        static constexpr const char *PATH = "platform_tests/nested/deeper/binary.bin";
        std::uint8_t _binary[256] = {};
        std::vector<std::uint8_t> _loadedBinary;
        std::vector<std::uint8_t> _loadedSingle;
        bool _savedBinary = false;
        bool _savedSingle = false;
        bool _deleted = false;
        bool _deletedMissing = true;
        bool _completed = false;
    };
}

namespace test {
    class platform_file_queue_order_and_data_copy_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_queue_order_and_data_copy_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            std::uint8_t buffer[2] = { 'A', 'B' };
            const auto save = [&](const char *name, const std::uint8_t *data, std::size_t size) {
                api.platform->saveFile(PATH, data, size, [this, name](bool result) {
                    _order += name;
                    _saved.push_back(result);
                });
            };
            const auto load = [&](const char *name) {
                api.platform->loadFile(PATH, [this, name](ByteDataPtr &&data, std::size_t size) {
                    _order += name;
                    _loaded.emplace_back(data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<null>", size);
                });
            };

            save("S", buffer, 1);
            buffer[0] = 'Z';
            load("L");
            buffer[0] = 'B';
            save("S", buffer, 2);
            load("L");
            save("D", nullptr, 0);
            load("L");
            _saveTasksCount = api.platform->getStatistics().fileSaveTasksCount;
            _loadTasksCount = api.platform->getStatistics().fileLoadTasksCount;

            save("S", buffer, 1);
            save("E", buffer, 0);
            save("E", buffer, 0);
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_saveTasksCount, 3);
            EXPECT_EQ(_loadTasksCount, 3);
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_EQ(_order, "SLSLDLSEE");
            EXPECT_EQ(_loaded.size(), 3);
            EXPECT_EQ(_loaded[0].first, "A");
            EXPECT_EQ(_loaded[1].first, "BB");
            EXPECT_EQ(_loaded[2].first, "<null>");
            EXPECT_EQ(_loaded[2].second, 0);
            EXPECT_EQ(_saved.size(), 6);
            EXPECT_TRUE(_saved[0]);
            EXPECT_TRUE(_saved[1]);
            EXPECT_TRUE(_saved[2]);
            EXPECT_TRUE(_saved[3]);
            EXPECT_TRUE(_saved[4]);
            EXPECT_FALSE(_saved[5]);
            return true;
        }

    private:
        static constexpr const char *PATH = "platform_tests/file_queue.txt";
        std::size_t _saveTasksCount = 0;
        std::size_t _loadTasksCount = 0;
        std::string _order;
        std::vector<bool> _saved;
        std::vector<std::pair<std::string, std::size_t>> _loaded;
    };
}

namespace test {
    class platform_file_invalid_paths_and_path_copy_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_invalid_paths_and_path_copy_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const auto save = [&](const char *path, const char *data, const char *name) {
                api.platform->saveFile(path, reinterpret_cast<const std::uint8_t *>(data), data ? std::strlen(data) : 0, [this, name](bool result) {
                    _order += name;
                    _saved.push_back(result);
                });
            };
            const auto load = [&](const char *path, const char *name) {
                api.platform->loadFile(path, [this, name](ByteDataPtr &&data, std::size_t size) {
                    _order += name;
                    _loaded.emplace_back(data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<null>", size);
                });
            };
            char buffer[64] = {};
            const auto assign = [&](const char *path) {
                std::memcpy(buffer, path, std::strlen(path) + 1);
            };

            load("platform_tests/missing_dir/none.txt", "M");
            save(BLOCKER_PATH, "blocker", "B");
            save("platform_tests/file_blocker.txt/child.bin", "child", "S");
            load("platform_tests/file_blocker.txt/child.bin", "C");
            load(BLOCKER_PATH, "F");
            assign(COPY_PATH);
            save(buffer, "copied", "P");
            assign("platform_tests/file_overwritten.txt");
            assign(COPY_PATH);
            load(buffer, "L");
            assign("platform_tests/missing_dir/none.txt");
            _saveTasksCount = api.platform->getStatistics().fileSaveTasksCount;
            _loadTasksCount = api.platform->getStatistics().fileLoadTasksCount;
            save(COPY_PATH, nullptr, "D");
            save(BLOCKER_PATH, nullptr, "E");
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_saveTasksCount, 3);
            EXPECT_EQ(_loadTasksCount, 4);
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_EQ(_order, "MBSCFPLDE");
            EXPECT_EQ(_loaded.size(), 4);
            EXPECT_EQ(_loaded[0].first, "<null>");
            EXPECT_EQ(_loaded[0].second, 0);
            EXPECT_EQ(_loaded[1].first, "<null>");
            EXPECT_EQ(_loaded[1].second, 0);
            EXPECT_EQ(_loaded[2].first, "blocker");
            EXPECT_EQ(_loaded[3].first, "copied");
            EXPECT_EQ(_saved.size(), 5);
            EXPECT_TRUE(_saved[0]);
            EXPECT_FALSE(_saved[1]);
            EXPECT_TRUE(_saved[2]);
            EXPECT_TRUE(_saved[3]);
            EXPECT_TRUE(_saved[4]);
            return true;
        }

    private:
        static constexpr const char *COPY_PATH = "platform_tests/file_path_copy.txt";
        static constexpr const char *BLOCKER_PATH = "platform_tests/file_blocker.txt";
        std::size_t _saveTasksCount = 0;
        std::size_t _loadTasksCount = 0;
        std::string _order;
        std::vector<bool> _saved;
        std::vector<std::pair<std::string, std::size_t>> _loaded;
    };
}

namespace test {
    class platform_file_directory_paths_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_directory_paths_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const auto save = [&](const char *path, const char *data) {
                api.platform->saveFile(path, reinterpret_cast<const std::uint8_t *>(data), data ? std::strlen(data) : 0, [this](bool result) {
                    _order += result ? "1" : "0";
                });
            };
            const auto load = [&](const char *path) {
                api.platform->loadFile(path, [this](ByteDataPtr &&data, std::size_t size) {
                    _order += data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<null:" + std::to_string(size) + ">";
                });
            };

            save(FILE_PATH, "a");
            load(DIR_PATH);
            load("platform_tests/dirs");
            save(DIR_PATH, "x");
            load(FILE_PATH);
            save(DIR_PATH, nullptr);
            load(FILE_PATH);
            save(FILE_PATH, nullptr);
            load(FILE_PATH);
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_order, "1<null:0><null:0>0a0a1<null:0>");
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            return true;
        }

    private:
        static constexpr const char *DIR_PATH = "platform_tests/dirs/sub";
        static constexpr const char *FILE_PATH = "platform_tests/dirs/sub/a.txt";
        std::string _order;
    };
}

namespace test {
    class platform_file_large_binary_roundtrip_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_large_binary_roundtrip_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            std::uint32_t seed = 12345;
            _large.resize(4 * 1024 * 1024 + 3);
            for (std::size_t i = 0; i < _large.size(); i++) {
                const std::size_t k = i % 1000;
                seed = seed * 1664525u + 1013904223u;
                _large[i] = k < 16 ? 0x00 : k < 32 ? 0xFF : k < 40 ? "\r\n\n\r\r\n\n\n"[k - 32] : std::uint8_t(seed >> 24);
            }
            _small.resize(1024 * 1024);
            for (std::size_t i = 0; i < _small.size(); i++) {
                _small[i] = ~_large[i + 7];
            }
            const auto save = [&](const std::uint8_t *data, std::size_t size) {
                api.platform->saveFile(PATH, data, size, [this](bool result) {
                    _saved += result ? "1" : "0";
                });
            };
            const auto load = [&](std::vector<std::uint8_t> &out) {
                api.platform->loadFile(PATH, [&out](ByteDataPtr &&data, std::size_t size) {
                    out.assign(data.get(), data.get() + size);
                });
            };
            save(_large.data(), _large.size());
            _saveTasksCount = api.platform->getStatistics().fileSaveTasksCount;
            load(_loadedLarge);
            save(_small.data(), _small.size());
            load(_loadedSmall);
            save(nullptr, 0);
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_saveTasksCount, 1);
            EXPECT_EQ(_saved, "111");
            EXPECT_EQ(_loadedLarge.size(), 4194307);
            EXPECT_TRUE(_loadedLarge == _large);
            EXPECT_EQ(_loadedSmall.size(), 1048576);
            EXPECT_TRUE(_loadedSmall == _small);
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            return true;
        }

    private:
        static constexpr const char *PATH = "platform_tests/large.bin";
        std::size_t _saveTasksCount = 0;
        std::string _saved;
        std::vector<std::uint8_t> _large;
        std::vector<std::uint8_t> _small;
        std::vector<std::uint8_t> _loadedLarge;
        std::vector<std::uint8_t> _loadedSmall;
    };
}

namespace test {
    class platform_file_special_char_names_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_special_char_names_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const auto load = [&](const char *path, std::string &out) {
                api.platform->loadFile(path, [&out](ByteDataPtr &&data, std::size_t size) {
                    out += data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<null>";
                    out += "|";
                });
            };
            for (const char *path : PATHS) {
                api.platform->saveFile(path, reinterpret_cast<const std::uint8_t *>(path), std::strlen(path), [this](bool result) {
                    _saved += result ? "1" : "0";
                });
            }
            for (const char *path : PATHS) {
                load(path, _loadedAfterSave);
            }
            for (const char *path : PATHS) {
                api.platform->saveFile(path, nullptr, 0, [this](bool result) {
                    _deleted += result ? "1" : "0";
                });
            }
            for (const char *path : PATHS) {
                load(path, _loadedAfterDelete);
            }
        }
        bool testResult(const API &api) override {
            std::string expected;
            for (const char *path : PATHS) {
                expected += std::string(path) + "|";
            }
            EXPECT_EQ(_saved, "11111111");
            EXPECT_EQ(_loadedAfterSave, expected);
            EXPECT_EQ(_deleted, "11111111");
            EXPECT_EQ(_loadedAfterDelete, "<null>|<null>|<null>|<null>|<null>|<null>|<null>|<null>|");
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            return true;
        }

    private:
        static constexpr const char *PATHS[] = {
            "platform_tests/sp ec.txt",
            "platform_tests/hash",
            "platform_tests/dir with space/a b.txt",
            "platform_tests/sp%20ec.txt",
            "platform_tests/plus+amp&eq=.txt",
            "platform_tests/hash#tag.txt",
            "platform_tests/multi.dot.name.v2.bin",
            "platform_tests/tilde~at@bang!(1).txt",
        };
        std::string _saved;
        std::string _deleted;
        std::string _loadedAfterSave;
        std::string _loadedAfterDelete;
    };
}

namespace test {
    class platform_file_utf8_names_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_file_utf8_names_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const auto load = [&](const char *path, std::string &out) {
                api.platform->loadFile(path, [&out](ByteDataPtr &&data, std::size_t size) {
                    out += data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<null>";
                    out += "|";
                });
            };
            for (const char *path : PATHS) {
                api.platform->saveFile(path, reinterpret_cast<const std::uint8_t *>(path), std::strlen(path), [this](bool result) {
                    _saved += result ? "1" : "0";
                });
            }
            for (const char *path : PATHS) {
                load(path, _loadedAfterSave);
            }
            for (const char *path : PATHS) {
                api.platform->saveFile(path, nullptr, 0, [this](bool result) {
                    _deleted += result ? "1" : "0";
                });
            }
            for (const char *path : PATHS) {
                load(path, _loadedAfterDelete);
            }
        }
        bool testResult(const API &api) override {
            std::string expected;
            for (const char *path : PATHS) {
                expected += std::string(path) + "|";
            }
            EXPECT_EQ(_saved, "11111");
            EXPECT_EQ(_loadedAfterSave, expected);
            EXPECT_EQ(_deleted, "11111");
            EXPECT_EQ(_loadedAfterDelete, "<null>|<null>|<null>|<null>|<null>|");
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            return true;
        }

    private:
        static constexpr const char *PATHS[] = {
            "platform_tests/\xD1\x8E\xD0\xBD\xD0\xB8\xD0\xBA\xD0\xBE\xD0\xB4/\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB.txt",
            "platform_tests/\xE2\x82\xAC\xE6\x97\xA5\xE6\x9C\xAC.bin",
            "platform_tests/emoji_\xF0\x9F\x98\x80.txt",
            "platform_tests/\xD0\xB0.txt",
            "platform_tests/\xD0\xB1.txt",
        };
        std::string _saved;
        std::string _deleted;
        std::string _loadedAfterSave;
        std::string _loadedAfterDelete;
    };
}

namespace test {
    class platform_execute_async_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_execute_async_test>();
        }
        void init(const API &api) override {
            struct Context {
                int result = 0;
            };
            api.platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Context>>([](Context &ctx) {
                ctx.result = 42;
            },
            [this](Context &ctx) {
                _result = ctx.result;
            }));
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_result, 42);
            return true;
        }

    private:
        int _result = 0;
    };
}

namespace test {
    class platform_async_work_in_progress_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_async_work_in_progress_test>();
        }
        void init(const API &api) override {
            struct Context {
                int result = 0;
            };
            _progressBefore = api.platform->isAsyncWorkInProgress();
            for (int i = 0; i < TASKS_COUNT; i++) {
                api.platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Context>>([i](Context &ctx) {
                    ctx.result = i + 1;
                },
                [this, i, platform = api.platform](Context &ctx) {
                    _results[i] = ctx.result;
                    _progressInMain[i] = platform->isAsyncWorkInProgress();
                }));
            }
            _progressAfter = api.platform->isAsyncWorkInProgress();
        }
        bool testResult(const API &api) override {
            EXPECT_FALSE(_progressBefore);
            EXPECT_TRUE(_progressAfter);
            EXPECT_FALSE(api.platform->isAsyncWorkInProgress());
            for (int i = 0; i < TASKS_COUNT; i++) {
                EXPECT_EQ(_results[i], i + 1);
                EXPECT_TRUE(_progressInMain[i]);
            }
            return true;
        }

    private:
        static constexpr int TASKS_COUNT = 3;
        bool _progressBefore = true;
        bool _progressAfter = false;
        int _results[TASKS_COUNT] = {};
        bool _progressInMain[TASKS_COUNT] = {};
    };
}

namespace test {
    class platform_async_task_order_and_nesting_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_async_task_order_and_nesting_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            for (int i = 0; i < TASKS_COUNT; i++) {
                api.platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Context>>([i](Context &ctx) {
                    volatile int sink = 0;
                    for (int k = 0; k < (TASKS_COUNT - i) * 200000; k++) {
                        sink = k;
                    }
                    ctx.value = i * 10;
                },
                [this, i, platform = api.platform](Context &ctx) {
                    _order.push_back(ctx.value);
                    _submittedBeforeMain = _submittedBeforeMain && _submitted > i;
                    _progressInMain = _progressInMain && platform->isAsyncWorkInProgress();
                    if (i == 0) {
                        platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Context>>([](Context &ctx) {
                            ctx.value = NESTED_VALUE;
                        },
                        [this, platform](Context &ctx) {
                            _order.push_back(ctx.value);
                            _progressInNested = platform->isAsyncWorkInProgress();
                        }));
                    }
                }));
                _submitted++;
                if (i == TASKS_COUNT / 2) {
                    api.platform->loadFile("platform_tests/file_5.txt", [this, platform = api.platform](ByteDataPtr &&, std::size_t size) {
                        _loadedSize = size;
                        _progressInLoad = platform->isAsyncWorkInProgress();
                    });
                }
            }
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_submittedBeforeMain);
            EXPECT_TRUE(_progressInMain);
            EXPECT_TRUE(_progressInNested);
            EXPECT_TRUE(_progressInLoad);
            EXPECT_EQ(_loadedSize, 5);
            EXPECT_FALSE(api.platform->isAsyncWorkInProgress());
            EXPECT_EQ(_order.size(), TASKS_COUNT + 1);
            for (int i = 0; i < TASKS_COUNT; i++) {
                EXPECT_EQ(_order[i], i * 10);
            }
            EXPECT_EQ(_order[TASKS_COUNT], NESTED_VALUE);
            return true;
        }

    private:
        struct Context {
            int value = -1;
        };
        static constexpr int TASKS_COUNT = 8;
        static constexpr int NESTED_VALUE = 1000;
        int _submitted = 0;
        bool _submittedBeforeMain = true;
        bool _progressInMain = true;
        bool _progressInNested = false;
        bool _progressInLoad = false;
        std::size_t _loadedSize = 0;
        std::vector<int> _order;
    };
}

namespace test {
    class platform_async_work_in_progress_file_ops_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_async_work_in_progress_file_ops_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            _progressBefore = api.platform->isAsyncWorkInProgress();
            api.platform->loadFile("platform_tests/file_5.txt", [this, platform = api.platform](ByteDataPtr &&, std::size_t) {
                _order.push_back(0);
                _progressInLoad = platform->isAsyncWorkInProgress();
                _loadTasksInLoad = platform->getStatistics().fileLoadTasksCount;
                const char *content = "progress";
                platform->saveFile("platform_tests/file_progress.txt", reinterpret_cast<const std::uint8_t *>(content), 8, [this, platform](bool) {
                    _order.push_back(1);
                    _progressInSave = platform->isAsyncWorkInProgress();
                    _saveTasksInSave = platform->getStatistics().fileSaveTasksCount;
                    _loadTasksInSave = platform->getStatistics().fileLoadTasksCount;
                    platform->loadFile("platform_tests/file_missing.txt", [this, platform](ByteDataPtr &&data, std::size_t size) {
                        _order.push_back(2);
                        _progressInMissing = platform->isAsyncWorkInProgress();
                        _missingFailed = data == nullptr && size == 0;
                        platform->saveFile("platform_tests/file_progress.txt", nullptr, 0, [this](bool result) {
                            _order.push_back(3);
                            _deleted = result;
                        });
                    });
                });
            });
            _progressAfter = api.platform->isAsyncWorkInProgress();
        }
        bool testResult(const API &api) override {
            EXPECT_FALSE(_progressBefore);
            EXPECT_TRUE(_progressAfter);
            EXPECT_TRUE(_progressInLoad);
            EXPECT_EQ(_loadTasksInLoad, 1);
            EXPECT_TRUE(_progressInSave);
            EXPECT_EQ(_saveTasksInSave, 1);
            EXPECT_EQ(_loadTasksInSave, 0);
            EXPECT_TRUE(_progressInMissing);
            EXPECT_TRUE(_missingFailed);
            EXPECT_TRUE(_deleted);
            EXPECT_FALSE(api.platform->isAsyncWorkInProgress());
            EXPECT_EQ(api.platform->getStatistics().fileSaveTasksCount, 0);
            EXPECT_EQ(api.platform->getStatistics().fileLoadTasksCount, 0);
            EXPECT_EQ(_order, std::vector<int>({0, 1, 2, 3}));
            return true;
        }

    private:
        bool _progressBefore = true;
        bool _progressAfter = false;
        bool _progressInLoad = false;
        bool _progressInSave = false;
        bool _progressInMissing = false;
        bool _missingFailed = false;
        bool _deleted = false;
        std::size_t _loadTasksInLoad = 0;
        std::size_t _saveTasksInSave = 0;
        std::size_t _loadTasksInSave = 1;
        std::vector<int> _order;
    };
}

namespace test {
    class platform_custom_async_task_lifecycle_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<platform_custom_async_task_lifecycle_test>();
        }
        void init(const API &api) override {
            for (int i = 0; i < TASKS_COUNT; i++) {
                api.platform->executeAsync(std::make_unique<LoggingTask>(_log, i));
                _syncMainOrDestroy[i] = _log.counts[MAIN][i] + _log.counts[DESTROY][i] != 0;
            }
            auto task = std::make_unique<foundation::CommonAsyncTask<Context>>([](Context &) {}, [this](Context &ctx) {
                _useCountInMain = ctx.shared.use_count();
            });
            task->shared = _shared;
            api.platform->executeAsync(std::move(task));
        }
        bool testResult(const API &api) override {
            EXPECT_FALSE(api.platform->isAsyncWorkInProgress());
            for (int i = 0; i < TASKS_COUNT; i++) {
                EXPECT_FALSE(_syncMainOrDestroy[i]);
                EXPECT_EQ(_log.counts[BACKGROUND][i], 1);
                EXPECT_EQ(_log.counts[MAIN][i], 1);
                EXPECT_EQ(_log.counts[DESTROY][i], 1);
                EXPECT_LT(_log.stamps[BACKGROUND][i], _log.stamps[MAIN][i]);
                EXPECT_LT(_log.stamps[MAIN][i], _log.stamps[DESTROY][i]);
                EXPECT_LT(i == 0 ? 0 : _log.stamps[MAIN][i - 1], _log.stamps[MAIN][i]);
            }
            EXPECT_EQ(_useCountInMain, 2);
            EXPECT_EQ(_shared.use_count(), 1);
            return true;
        }

    private:
        static constexpr int TASKS_COUNT = 4;
        enum Stage { BACKGROUND, MAIN, DESTROY };
        struct Log {
            std::atomic<int> sequence = 0;
            int stamps[3][TASKS_COUNT] = {};
            int counts[3][TASKS_COUNT] = {};
            void add(Stage stage, int index) {
                stamps[stage][index] = ++sequence;
                counts[stage][index]++;
            }
        };
        class LoggingTask : public foundation::AsyncTask {
        public:
            LoggingTask(Log &log, int index) : _log(log), _index(index) {}
            ~LoggingTask() override { _log.add(DESTROY, _index); }
            void executeInBackground() override { _log.add(BACKGROUND, _index); }
            void executeInMainThread() override { _log.add(MAIN, _index); }

        private:
            Log &_log;
            int _index;
        };
        struct Context {
            std::shared_ptr<int> shared;
        };
        Log _log;
        bool _syncMainOrDestroy[TASKS_COUNT] = {};
        std::shared_ptr<int> _shared = std::make_shared<int>(0);
        long _useCountInMain = 0;
    };
}


namespace test {
    void registerPlatformTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(platform_uniquty_test);
        REGISTER_UNIT_TEST(platform_screen_scale_test);
        REGISTER_UNIT_TEST(platform_keyboard_event_handlers_test);
        REGISTER_UNIT_TEST(platform_keyboard_all_keys_roundtrip_test);
        REGISTER_UNIT_TEST(platform_pointer_event_handlers_test);
        REGISTER_UNIT_TEST(platform_pointer_coordinates_override_test);
        REGISTER_UNIT_TEST(platform_pointer_hover_wheel_test);
        REGISTER_UNIT_TEST(platform_pointer_cancel_test);
        REGISTER_UNIT_TEST(platform_pointer_buttons_test);
        REGISTER_UNIT_TEST(platform_pointer_window_edges_test);
        REGISTER_UNIT_TEST(platform_screen_size_test);
        REGISTER_UNIT_TEST(platform_editor_event_handlers_test);
        REGISTER_UNIT_TEST(platform_editor_loopback_payload_test);
        REGISTER_UNIT_TEST(platform_editor_loopback_reentry_test);
        REGISTER_UNIT_TEST(platform_handlers_bottom_order_test);
        REGISTER_UNIT_TEST(platform_event_handlers_count_test);
        REGISTER_UNIT_TEST(platform_remove_handler_during_dispatch_test);
        REGISTER_UNIT_TEST(platform_remove_pointer_editor_handler_during_dispatch_test);
        REGISTER_UNIT_TEST(platform_handler_tokens_test);
        REGISTER_UNIT_TEST(platform_add_handler_during_dispatch_test);
        REGISTER_STEP_TEST(platform_file_loading_test);
        REGISTER_STEP_TEST(platform_file_save_and_loading_chain_test);
        REGISTER_STEP_TEST(platform_file_overwrite_and_multiple_loading_test);
        REGISTER_STEP_TEST(platform_file_delete_and_loading_fail_test);
        REGISTER_STEP_TEST(platform_file_binary_nested_save_test);
        REGISTER_STEP_TEST(platform_file_queue_order_and_data_copy_test);
        REGISTER_STEP_TEST(platform_file_invalid_paths_and_path_copy_test);
        REGISTER_STEP_TEST(platform_file_special_char_names_test);
        REGISTER_STEP_TEST(platform_file_utf8_names_test);
        REGISTER_STEP_TEST(platform_file_directory_paths_test);
        REGISTER_STEP_TEST(platform_file_large_binary_roundtrip_test);
        REGISTER_STEP_TEST(platform_execute_async_test);
        REGISTER_STEP_TEST(platform_async_work_in_progress_test);
        REGISTER_STEP_TEST(platform_async_task_order_and_nesting_test);
        REGISTER_STEP_TEST(platform_async_work_in_progress_file_ops_test);
        REGISTER_STEP_TEST(platform_custom_async_task_lifecycle_test);
    }
}
