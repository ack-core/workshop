
#include "runner.h"
#include "ui/extensions.h"

namespace {
    math::vector2f stage_send_pointer(const test::API &api, foundation::PlatformPointerEventArgs::EventType type, float x, float y, std::size_t id = 0) {
        const float scale = api.platform->getScreenScale();
        foundation::PlatformPointerEventArgs args {};
        args.type = type;
        args.pointerID = id;
        args.coordinateX = std::floor(x * scale + 0.5f);
        args.coordinateY = std::floor(y * scale + 0.5f);
        api.platform->sendPointerEvent(args);
        return {args.coordinateX / scale, args.coordinateY / scale};
    }

    void stage_set_prefabs(const test::API &api) {
        const char *strings[] = {
            "stage_tests/template", R"(
                root {
                    type : string = "pivot"
                    offsetAndSize : vector4f = 10.0 20.0 0.0 0.0
                }
                root.panel {
                    type : string = "img9slice"
                    offsetAndSize : vector4f = 5.0 6.0 100.0 50.0
                    texture : string = "stage_tests/stage_texture"
                    sliceArgs : vector3f = 2.0 2.0 4.0
                    fill : string = "REPEAT"
                }
                root.panel.icon {
                    type : string = "image"
                    anchor : string = "MIDDLE_CENTER"
                    offsetAndSize : vector4f = 0.0 0.0 20.0 10.0
                    texture : string = "stage_tests/stage_texture"
                }
                root.panel.label {
                    type : string = "textline"
                    offsetAndSize : vector4f = 3.0 4.0 0.0 0.0
                }
                root.panel.text {
                    type : string = "textblock"
                    anchor : string = "BOTTOM_RIGHT"
                    textAlign : string = "RIGHT"
                    offsetAndSize : vector4f = 1.0 2.0 30.0 8.0
                }
                root.clip {
                    type : string = "crop"
                    anchor : string = "UNKNOWN"
                    offsetAndSize : vector4f = 2.0 3.0 40.0 30.0
                }
            )",
            "stage_tests/sub", R"(
                sub {
                    type : string = "pivot"
                    offsetAndSize : vector4f = 1.0 1.0 0.0 0.0
                }
                sub.child {
                    type : string = "pivot"
                }
            )",
            "stage_tests/broken", R"(
                broken {
                    type : string = "pivot"
                }
                broken.a {
                    type : string = "unknown"
                }
                broken.b {
                    type : string = "pivot"
                }
            )",
            "stage_tests/custom", R"(
                custom {
                    type : string = "test_custom"
                }
            )",
            "stage_tests/wrapper", R"(
                w {
                    type : string = "pivot"
                }
                w.x {
                    type : string = "test_wrapper"
                    offsetAndSize : vector4f = 3.0 4.0 0.0 0.0
                }
            )",
        };
        std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', std::uint8_t(std::size(strings) / 2), 0, 0, 0};
        for (const std::string str : strings) {
            const std::uint32_t size = std::uint32_t(str.length() + 5);
            data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
            data.insert(data.end(), str.begin(), str.end());
            data.push_back(0);
        }
        api.resourceProvider->setPrefabsData(data.data(), data.size());
    }

    struct StageTestWrapper : public ui::StageInterface::Element {
        static inline int destroyed = 0;
        StageTestWrapper(const ui::ElementPtr &base) : _base(base) {}
        ~StageTestWrapper() override { destroyed++; }
        using Element::getChildByName;

        auto get() -> ui::ElementPtr override { return _base->get(); }
        auto getPosition() const -> const math::vector2f & override { return _base->getPosition(); }
        auto getSize() const -> const math::vector2f & override { return _base->getSize(); }
        void setAnchor(const ui::ElementPtr &target, ui::Anchor anchor) override { _base->setAnchor(target, anchor); }
        void setAnchorOffset(const math::vector2f &offset) override { _base->setAnchorOffset(offset); }
        void setRotation(float angleDegrees) override { _base->setRotation(angleDegrees); }
        auto getRotation() const -> float override { return _base->getRotation(); }
        void setScale(float scale) override { _base->setScale(scale); }
        auto getScale() const -> float override { return _base->getScale(); }
        auto getChildByName(const char *name) -> ui::ElementPtr override { return _base->getChildByName(name); }
        void clear() override { _base->clear(); }

        ui::ElementPtr _base;
    };
}

namespace test {
    bool stage_statistics_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        const char *STAGE_TEXTURE = "stage_tests/stage_texture";
        {
            ui::PivotPtr pivot = api.stage->addPivot(nullptr, {});
            ui::CropPtr crop = api.stage->addCrop(nullptr, {});
            ui::ImagePtr image = api.stage->addImage(nullptr, {.texture = STAGE_TEXTURE});
            ui::Img9SlicePtr slice = api.stage->addImg9Slice(nullptr, {.texture = STAGE_TEXTURE});
            ui::TextLinePtr line = api.stage->addTextLine(nullptr, {});
            ui::TextBlockPtr block = api.stage->addTextBlock(nullptr, {});
            EXPECT_NOT_EQ(image, nullptr);                  // image with existing texture is created
            EXPECT_NOT_EQ(slice, nullptr);                  // 9-slice with existing texture is created

            const std::uint32_t pixel = 0xffffffff;
            image->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {&pixel}));
            api.stage->updateAndDraw(0.0f);

            const ui::StageInterface::StatInfo stats = api.stage->getStatistics();
            EXPECT_EQ(stats.totalElementsCount, 6);         // all elements
            EXPECT_EQ(stats.topLevelElementsCount, 6);      // all elements are top level
            EXPECT_EQ(stats.pivotsCount, 1);                // one pivot
            EXPECT_EQ(stats.cropsCount, 1);                 // one crop
            EXPECT_EQ(stats.imagesCount, 1);                // one image
            EXPECT_EQ(stats.imgCustomsCount, 0);            // no custom images
            EXPECT_EQ(stats.img9SlicesCount, 1);            // one 9-slice
            EXPECT_EQ(stats.textLinesCount, 1);             // text block isn't counted as line
            EXPECT_EQ(stats.textBlocksCount, 1);            // one text block
            EXPECT_LT(0, stats.drawCallsCount);             // something is drawn
        }
        api.stage->updateAndDraw(0.0f);

        const ui::StageInterface::StatInfo after = api.stage->getStatistics();
        EXPECT_EQ(after.totalElementsCount, 0);             // released elements are removed
        EXPECT_EQ(after.topLevelElementsCount, 0);          // top level list is cleaned up
        EXPECT_EQ(after.pivotsCount, 0);                    // pivot destructor
        EXPECT_EQ(after.cropsCount, 0);                     // crop destructor
        EXPECT_EQ(after.imagesCount, 0);                    // image destructor
        EXPECT_EQ(after.img9SlicesCount, 0);                // 9-slice destructor
        EXPECT_EQ(after.textLinesCount, 0);                 // text line destructor
        EXPECT_EQ(after.textBlocksCount, 0);                // text block destructor
        EXPECT_EQ(after.drawCallsCount, 0);                 // nothing to draw
        return true;
    }

    bool stage_child_lifetime_test(const API &api) {
        ui::PivotPtr parent = api.stage->addPivot(nullptr, {});
        std::weak_ptr<ui::StageInterface::Pivot> child = api.stage->addPivot(parent, {});
        api.stage->updateAndDraw(0.0f);

        EXPECT_FALSE(child.expired());                                  // child is owned by parent
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 2);    // parent and child

        parent = nullptr;
        api.stage->updateAndDraw(0.0f);

        EXPECT_TRUE(child.expired());                                   // child is released with parent
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 0);    // nothing left
        return true;
    }

    bool stage_clear_test(const API &api) {
        {
            ui::PivotPtr pivot = api.stage->addPivot(nullptr, {});
            ui::TextLinePtr line = api.stage->addTextLine(pivot, {});
            ui::TextBlockPtr block = api.stage->addTextBlock(nullptr, {});
            api.stage->clear();
        }
        api.stage->updateAndDraw(0.0f);

        const ui::StageInterface::StatInfo stats = api.stage->getStatistics();
        EXPECT_EQ(stats.totalElementsCount, 0);                                 // all elements released
        EXPECT_EQ(stats.topLevelElementsCount, 0);                              // top level list is empty
        EXPECT_EQ(stats.pivotsCount, 0);                                        // pivot released
        EXPECT_EQ(stats.textLinesCount, 0);                                     // child line released
        EXPECT_EQ(stats.textBlocksCount, 0);                                    // block released
        return true;
    }

    bool stage_element_clear_children_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        const char *STAGE_TEXTURE = "stage_tests/stage_texture";
        ui::ImagePtr parent = api.stage->addImage(nullptr, {.offsetAndSize = {10.0f, 20.0f, 32.0f, 32.0f}, .texture = STAGE_TEXTURE});
        ui::ImagePtr child = api.stage->addImage(parent, {.texture = STAGE_TEXTURE});
        ui::PivotPtr pivot = api.stage->addPivot(parent, {});
        ui::TextLinePtr grandchild = api.stage->addTextLine(pivot, {});
        ui::CropPtr crop = api.stage->addCrop(parent, {});
        ui::PivotPtr sibling = api.stage->addPivot(nullptr, {});
        std::weak_ptr<ui::StageInterface::Pivot> siblingChild = api.stage->addPivot(sibling, {});

        EXPECT_EQ(parent->get(), parent);                   // get returns same element
        EXPECT_EQ(child->get(), child);                     // child get
        EXPECT_EQ(pivot->get(), pivot);                     // pivot get
        EXPECT_EQ(grandchild->get(), grandchild);           // grandchild get
        EXPECT_EQ(crop->get(), crop);                       // crop get
        api.stage->updateAndDraw(0.0f);

        const math::vector2f size = parent->getSize();
        const math::vector2f position = parent->getPosition();
        std::weak_ptr<ui::StageInterface::Image> weakChild = child;
        std::weak_ptr<ui::StageInterface::Pivot> weakPivot = pivot;
        std::weak_ptr<ui::StageInterface::TextLine> weakGrandchild = grandchild;
        std::weak_ptr<ui::StageInterface::Crop> weakCrop = crop;
        child = nullptr;
        pivot = nullptr;
        grandchild = nullptr;
        crop = nullptr;

        parent->clear();
        api.stage->updateAndDraw(0.0f);

        EXPECT_TRUE(weakChild.expired());                   // child image released
        EXPECT_TRUE(weakPivot.expired());                   // child pivot released
        EXPECT_TRUE(weakGrandchild.expired());              // grandchild released
        EXPECT_TRUE(weakCrop.expired());                    // child crop released
        EXPECT_FALSE(siblingChild.expired());               // sibling subtree untouched

        const ui::StageInterface::StatInfo stats = api.stage->getStatistics();
        EXPECT_EQ(stats.totalElementsCount, 3);             // parent, sibling and its child
        EXPECT_EQ(stats.topLevelElementsCount, 2);          // parent and sibling stay
        EXPECT_EQ(stats.imagesCount, 1);                    // parent image only
        EXPECT_EQ(stats.pivotsCount, 2);                    // sibling pivots only
        EXPECT_EQ(stats.cropsCount, 0);                     // crop released
        EXPECT_EQ(stats.textLinesCount, 0);                 // text line released
        EXPECT_EQ(parent->getSize(), size);                 // size unchanged
        EXPECT_EQ(parent->getPosition(), position);         // position unchanged
        return true;
    }

    bool stage_element_clear_interaction_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string presses;

        const auto addImage = [&](const ui::ElementPtr &parent, math::vector4f offsetAndSize, const char *name) {
            ui::ImagePtr image = api.stage->addImage(parent, {.offsetAndSize = offsetAndSize, .texture = "stage_tests/stage_texture"});
            image->setActionHandler([&presses, name](ui::Action action, float x, float y) {
                if (action == ui::Action::PRESS) {
                    presses += name;
                }
            });
            return image;
        };
        const auto tap = [&](float x, float y) {
            presses.clear();
            stage_send_pointer(api, EventType::START, x, y);
            stage_send_pointer(api, EventType::FINISH, x, y);
            return presses;
        };

        ui::ImagePtr parent = addImage(nullptr, {10.0f, 20.0f, 40.0f, 40.0f}, "P");
        addImage(parent, {0.0f, 0.0f, 16.0f, 16.0f}, "C");
        ui::ImagePtr sibling = addImage(nullptr, {80.0f, 20.0f, 16.0f, 16.0f}, "S");
        addImage(sibling, {0.0f, 0.0f, 16.0f, 16.0f}, "s");
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ(tap(18.0f, 28.0f), "C");                  // child receives press before clear
        parent->clear();
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(tap(18.0f, 28.0f), "P");                  // cleared child area reaches parent
        EXPECT_EQ(tap(88.0f, 28.0f), "s");                  // sibling's child untouched

        ui::ImagePtr fresh = addImage(parent, {20.0f, 10.0f, 16.0f, 16.0f}, "N");
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(fresh->getPosition(), math::vector2f(30.0f, 30.0f));      // new child positioned by anchor
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 4);       // new child counted
        EXPECT_EQ(tap(38.0f, 38.0f), "N");                  // new child receives presses

        sibling = addImage(nullptr, {80.0f, 80.0f, 16.0f, 16.0f}, "E");
        sibling->clear();
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 3);       // clear on childless element is no-op
        EXPECT_EQ(tap(88.0f, 88.0f), "E");                  // childless element still interactive
        return true;
    }

    bool stage_interaction_dispatch_order_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string presses;

        const auto addImage = [&](const ui::ElementPtr &parent) {
            return api.stage->addImage(parent, {.offsetAndSize = math::vector4f(parent ? math::vector2f(0.0f, 0.0f) : math::vector2f(10.0f, 20.0f), 0.0f, 0.0f), .texture = "stage_tests/stage_texture"});
        };
        ui::ImagePtr parent = addImage(nullptr);
        ui::ImagePtr child = addImage(parent);
        ui::ImagePtr passive = addImage(nullptr);
        ui::ImagePtr last = addImage(nullptr);

        const auto setHandler = [&](const ui::ImagePtr &image, const char *name) {
            image->setActionHandler([&presses, name](ui::Action action, float x, float y) {
                if (action == ui::Action::PRESS) {
                    presses += name;
                }
            });
        };
        setHandler(parent, "P");
        setHandler(child, "C");
        setHandler(last, "L");
        api.stage->updateAndDraw(0.0f);

        const float cx = 10.0f + 0.5f * child->getSize().x;
        const float cy = 20.0f + 0.5f * child->getSize().y;
        const auto tap = [&]() {
            presses.clear();
            stage_send_pointer(api, EventType::START, cx, cy);
            stage_send_pointer(api, EventType::FINISH, cx, cy);
            return presses;
        };

        EXPECT_EQ(tap(), "C");      // child before parent
        child->setLocked(true);
        EXPECT_EQ(tap(), "P");      // locked child passes to parent
        parent->setLocked(true);
        EXPECT_EQ(tap(), "L");      // passive image without handler is skipped
        return true;
    }

    bool stage_interactor_multi_pointer_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string callsA, callsB;

        const auto addImage = [&](float x, std::string &calls) {
            ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = {x, 20.0f, 0.0f, 0.0f}, .texture = "stage_tests/stage_texture"});
            image->setSize({16.0f, 16.0f});
            image->setActionHandler([&calls](ui::Action action, float x, float y) {
                calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
            });
            return image;
        };
        ui::ImagePtr a = addImage(10.0f, callsA);
        ui::ImagePtr b = addImage(40.0f, callsB);
        api.stage->updateAndDraw(0.0f);

        stage_send_pointer(api, EventType::START, 18.0f, 28.0f, 0);
        stage_send_pointer(api, EventType::START, 48.0f, 28.0f, 1);
        EXPECT_EQ(callsA, "P");         // pressed by pointer 0 only
        EXPECT_EQ(callsB, "P");         // pressed by pointer 1 only

        stage_send_pointer(api, EventType::MOVE, 2.0f, 3.0f, 1);
        stage_send_pointer(api, EventType::FINISH, 4.0f, 5.0f, 1);
        EXPECT_EQ(callsA, "P");         // pointer 1 move/release don't reach image held by pointer 0
        EXPECT_EQ(callsB, "PMR");       // pointer 1 move/release reach its image

        stage_send_pointer(api, EventType::START, 18.0f, 28.0f, 1);
        stage_send_pointer(api, EventType::MOVE, 19.0f, 29.0f, 1);
        stage_send_pointer(api, EventType::FINISH, 19.0f, 29.0f, 1);
        EXPECT_EQ(callsA, "P");         // held image isn't taken by another pointer

        stage_send_pointer(api, EventType::MOVE, 2.0f, 3.0f, 0);
        stage_send_pointer(api, EventType::FINISH, 2.0f, 3.0f, 0);
        EXPECT_EQ(callsA, "PMR");       // pointer 0 move and release outside reach its image

        callsA.clear();
        callsB.clear();
        stage_send_pointer(api, EventType::START, 18.0f, 28.0f, 1);
        stage_send_pointer(api, EventType::FINISH, 18.0f, 28.0f, 1);
        stage_send_pointer(api, EventType::START, 48.0f, 28.0f, 0);
        stage_send_pointer(api, EventType::FINISH, 48.0f, 28.0f, 0);
        EXPECT_EQ(callsA, "PR");        // new press by pointer 1 after releases
        EXPECT_EQ(callsB, "PR");        // new press by pointer 0 after releases
        return true;
    }

    bool stage_joystick_extension_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        const float c = std::floor(64.0f / u) * u;
        std::vector<math::vector2f> directions;

        ui::InteractorPtr joystick = api.stage->addExtensionElement(nullptr, ui::extensions::JoystickParams {
            .offsetAndSize = {c - 16.0f, c - 16.0f, 0.0f, 0.0f},
            .textureBackground = "stage_tests/stage_texture",
            .textureThumb = "stage_tests/stage_texture",
            .maxThumbOffset = 8.0f,
            .onChange = [&](const math::vector2f &direction) {
                directions.push_back(direction);
            }
        });
        api.stage->updateAndDraw(0.0f);

        EXPECT_NOT_EQ(joystick, nullptr);                               // created
        stage_send_pointer(api, EventType::START, c + u, c - u);
        EXPECT_EQ(directions.size(), 1);                                // press changes direction
        EXPECT_LT(std::fabs(directions[0].x - u / 8.0f), 0.001f);       // small offset right
        EXPECT_LT(std::fabs(directions[0].y - u / 8.0f), 0.001f);       // small offset up
        stage_send_pointer(api, EventType::MOVE, c, c + 40.0f * u);
        EXPECT_EQ(directions.size(), 2);                                // move changes direction
        EXPECT_LT(std::fabs(directions[1].x), 0.001f);                  // no horizontal offset
        EXPECT_LT(std::fabs(directions[1].y + 1.0f), 0.001f);           // clamped to max down
        stage_send_pointer(api, EventType::FINISH, c, c + 40.0f * u);
        EXPECT_EQ(directions.size(), 3);                                // release changes direction
        EXPECT_EQ_F(directions[2].x, 0.0f);                             // reset
        EXPECT_EQ_F(directions[2].y, 0.0f);                             // reset

        stage_send_pointer(api, EventType::START, c + 60.0f, c);
        stage_send_pointer(api, EventType::FINISH, c + 60.0f, c);
        EXPECT_EQ(directions.size(), 3);                                // press outside is ignored

        EXPECT_EQ(api.stage->addExtensionElement(nullptr, ui::extensions::JoystickParams {.textureBackground = "stage_tests/unknown"}), nullptr);  // unknown texture
        return true;
    }

    bool stage_template_test(const API &api) {
        stage_set_prefabs(api);
        const ui::ElementPtr root = api.stage->addTemplate(nullptr, "stage_tests/template");
        api.stage->updateAndDraw(0.0f);

        const ui::ElementPtr panel = api.stage->getElementByName("root.panel");
        const ui::ElementPtr icon = api.stage->getElementByName("root.panel.icon");
        const ui::ElementPtr label = api.stage->getElementByName("root.panel.label");
        const ui::ElementPtr text = api.stage->getElementByName("root.panel.text");
        const ui::ElementPtr clip = api.stage->getElementByName("root.clip");

        EXPECT_NOT_EQ(root, nullptr);                                                           // root is returned
        EXPECT_EQ(api.stage->getElementByName("root"), root);                                   // root by name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::Img9Slice>(panel), nullptr);// panel by full name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::Image>(icon), nullptr);     // icon by full name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::TextLine>(label), nullptr); // label by full name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::TextBlock>(text), nullptr); // text by full name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::Crop>(clip), nullptr);      // clip by full name
        EXPECT_EQ(api.stage->getElementByName("panel"), nullptr);                               // only full names
        EXPECT_EQ(root->getChildByName("root.panel.icon"), icon);                               // child of root tree

        EXPECT_EQ_F(root->getPosition().x, 10.0f);      // root offset
        EXPECT_EQ_F(root->getPosition().y, 20.0f);      // root offset
        EXPECT_EQ_F(panel->getPosition().x, 15.0f);     // panel relative to root
        EXPECT_EQ_F(panel->getPosition().y, 26.0f);     // panel relative to root
        EXPECT_EQ_F(panel->getSize().x, 100.0f);        // panel size
        EXPECT_EQ_F(panel->getSize().y, 50.0f);         // panel size
        EXPECT_EQ_F(icon->getPosition().x, 55.0f);      // icon centered in panel
        EXPECT_EQ_F(icon->getPosition().y, 46.0f);      // icon centered in panel
        EXPECT_EQ_F(icon->getSize().x, 20.0f);          // icon size
        EXPECT_EQ_F(label->getPosition().x, 18.0f);     // label relative to panel
        EXPECT_EQ_F(label->getPosition().y, 30.0f);     // label relative to panel
        EXPECT_EQ_F(text->getPosition().x, 84.0f);      // text at panel right
        EXPECT_EQ_F(text->getPosition().y, 66.0f);      // text at panel bottom
        EXPECT_EQ_F(text->getSize().x, 30.0f);          // text size
        EXPECT_EQ_F(clip->getPosition().x, 12.0f);      // unknown anchor falls back to top left
        EXPECT_EQ_F(clip->getPosition().y, 23.0f);      // unknown anchor falls back to top left
        EXPECT_EQ_F(clip->getSize().x, 40.0f);          // clip size

        const ui::StageInterface::StatInfo stats = api.stage->getStatistics();
        EXPECT_EQ(stats.totalElementsCount, 6);         // all template elements
        EXPECT_EQ(stats.topLevelElementsCount, 1);      // root only
        EXPECT_EQ(stats.pivotsCount, 1);                // root
        EXPECT_EQ(stats.img9SlicesCount, 1);            // panel
        EXPECT_EQ(stats.imagesCount, 1);                // icon
        EXPECT_EQ(stats.textLinesCount, 1);             // label
        EXPECT_EQ(stats.textBlocksCount, 1);            // text
        EXPECT_EQ(stats.cropsCount, 1);                 // clip
        api.stage->clear();
        return true;
    }

    bool stage_template_errors_test(const API &api) {
        api.platform->setSuppressOutput(true, true);
        stage_set_prefabs(api);
        api.stage->addTemplate(nullptr, "stage_tests/template");
        const ui::PivotPtr unnamed = api.stage->addPivot(nullptr, {});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ(api.stage->addTemplate(nullptr, "stage_tests/template"), nullptr);        // same root exists
        EXPECT_EQ(api.stage->addTemplate(nullptr, "stage_tests/unknown"), nullptr);         // unknown path
        EXPECT_NOT_EQ(api.stage->addTemplate(unnamed, "stage_tests/sub"), nullptr);         // under unnamed element
        EXPECT_EQ(api.stage->getElementByName("sub"), nullptr);                             // not accessible by name
        EXPECT_NOT_EQ(unnamed->getChildByName("sub.child"), nullptr);                       // accessible from parent

        const ui::ElementPtr sub = api.stage->addTemplate(api.stage->getElementByName("root.panel"), "stage_tests/sub");
        EXPECT_NOT_EQ(sub, nullptr);                                                        // under named element
        EXPECT_EQ(api.stage->getElementByName("root.panel.sub"), sub);                      // prefixed root name
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.sub.child"), nullptr);        // prefixed child name

        const ui::ElementPtr broken = api.stage->addTemplate(nullptr, "stage_tests/broken");
        EXPECT_NOT_EQ(broken, nullptr);                                                     // root before unknown type
        EXPECT_EQ(api.stage->getElementByName("broken.a"), nullptr);                        // unknown type isn't made
        EXPECT_EQ(api.stage->getElementByName("broken.b"), nullptr);                        // creation stopped
        api.stage->clear();
        return true;
    }

    bool stage_template_lifetime_test(const API &api) {
        stage_set_prefabs(api);
        api.stage->uiElementMakers["test_custom"] = [](ui::StageInterface &stage, const ui::ElementPtr &parent, const util::Description &desc) -> ui::ElementPtr {
            return stage.addPivot(parent, {.offsetAndSize = {7.0f, 9.0f, 0.0f, 0.0f}});
        };
        const ui::ElementPtr custom = api.stage->addTemplate(nullptr, "stage_tests/custom");
        api.stage->uiElementMakers.erase("test_custom");
        api.stage->addTemplate(nullptr, "stage_tests/template");
        api.stage->updateAndDraw(0.0f);

        EXPECT_NOT_EQ(custom, nullptr);                                                     // user maker is used
        EXPECT_EQ_F(custom->getPosition().x, 7.0f);                                         // made by user maker
        EXPECT_EQ_F(custom->getPosition().y, 9.0f);                                         // made by user maker
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);             // template root held by stage
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 7);                        // nothing released

        api.stage->clear();
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(api.stage->getElementByName("root"), nullptr);                            // cleared
        EXPECT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);                 // cleared
        EXPECT_NOT_EQ(api.stage->addTemplate(nullptr, "stage_tests/template"), nullptr);    // re-added after clear
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);             // re-added after clear
        api.stage->clear();
        return true;
    }

    bool stage_template_remove_test(const API &api) {
        stage_set_prefabs(api);
        api.stage->addTemplate(nullptr, "stage_tests/template");
        api.stage->updateAndDraw(0.0f);

        EXPECT_FALSE(api.stage->removeElementByName("root.unknown"));                       // no such element
        EXPECT_TRUE(api.stage->removeElementByName("root.panel"));                          // child removed
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(api.stage->getElementByName("root.panel"), nullptr);                      // child not found
        EXPECT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);                 // subtree not found
        EXPECT_NOT_EQ(api.stage->getElementByName("root.clip"), nullptr);                   // sibling kept
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 2);                        // root and clip left

        EXPECT_TRUE(api.stage->removeElementByName("root"));                                // root removed
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(api.stage->getElementByName("root"), nullptr);                            // root not found
        EXPECT_EQ(api.stage->getElementByName("root.clip"), nullptr);                       // subtree not found
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 0);                        // all released
        EXPECT_EQ(api.stage->getStatistics().topLevelElementsCount, 0);                     // all released
        EXPECT_FALSE(api.stage->removeElementByName("root"));                               // already removed

        EXPECT_NOT_EQ(api.stage->addTemplate(nullptr, "stage_tests/template"), nullptr);    // re-added after remove
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);             // re-added after remove
        api.stage->clear();
        return true;
    }

    bool stage_template_override_root_name_test(const API &api) {
        api.platform->setSuppressOutput(true, true);
        stage_set_prefabs(api);
        api.stage->addTemplate(nullptr, "stage_tests/template");
        const ui::ElementPtr root2 = api.stage->addTemplate(nullptr, "stage_tests/template", "root2");
        api.stage->updateAndDraw(0.0f);

        ui::ElementPtr icon = api.stage->getElementByName("root.panel.icon");
        const ui::ElementPtr icon2 = api.stage->getElementByName("root2.panel.icon");
        const ui::ElementPtr text2 = api.stage->getElementByName("root2.panel.text");
        const ui::ElementPtr clip2 = api.stage->getElementByName("root2.clip");

        EXPECT_NOT_EQ(root2, nullptr);                                                          // added with override
        EXPECT_EQ(api.stage->getElementByName("root2"), root2);                                 // overridden root by name
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::Image>(icon2), nullptr);    // icon renamed
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::TextBlock>(text2), nullptr);// text renamed
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<ui::StageInterface::Crop>(clip2), nullptr);     // clip renamed
        EXPECT_NOT_EQ(api.stage->getElementByName("root2.panel.label"), nullptr);               // label renamed
        EXPECT_NOT_EQ(icon2, icon);                                                             // separate tree
        EXPECT_EQ(root2->getChildByName("root2.panel.icon"), icon2);                            // child of overridden tree
        EXPECT_EQ_F(icon2->getPosition().x, icon->getPosition().x);                             // same layout
        EXPECT_EQ_F(icon2->getPosition().y, icon->getPosition().y);                             // same layout
        EXPECT_EQ_F(clip2->getSize().x, 40.0f);                                                 // same size
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 12);                           // two trees
        EXPECT_EQ(api.stage->getStatistics().topLevelElementsCount, 2);                         // two roots

        EXPECT_EQ(api.stage->addTemplate(nullptr, "stage_tests/template", "root2"), nullptr);   // overridden root exists
        EXPECT_EQ(api.stage->addTemplate(nullptr, "stage_tests/template", "root"), nullptr);    // original root exists

        EXPECT_NOT_EQ(api.stage->addTemplate(api.stage->getElementByName("root.panel"), "stage_tests/sub", "other"), nullptr);  // under named element
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.other"), nullptr);                // prefixed override
        EXPECT_NOT_EQ(api.stage->getElementByName("root.panel.other.child"), nullptr);          // prefixed override child
        EXPECT_EQ(api.stage->getElementByName("root.panel.sub"), nullptr);                      // original name unused

        icon = nullptr;
        EXPECT_TRUE(api.stage->removeElementByName("root"));                                    // original removed
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(api.stage->getElementByName("root.panel.icon"), nullptr);                     // original tree removed
        EXPECT_EQ(api.stage->getElementByName("root2"), root2);                                 // prefix requires dot
        EXPECT_EQ(api.stage->getElementByName("root2.panel.icon"), icon2);                      // prefix requires dot
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 6);                            // original tree released

        const ui::PivotPtr unnamed = api.stage->addPivot(nullptr, {});
        EXPECT_NOT_EQ(api.stage->addTemplate(unnamed, "stage_tests/sub", "hidden"), nullptr);   // under unnamed element
        EXPECT_EQ(api.stage->getElementByName("hidden"), nullptr);                              // not accessible by name
        EXPECT_NOT_EQ(unnamed->getChildByName("hidden.child"), nullptr);                        // accessible from parent
        api.stage->clear();
        return true;
    }

    bool stage_register_wrapper_test(const API &api) {
        stage_set_prefabs(api);
        StageTestWrapper::destroyed = 0;
        api.stage->uiElementMakers["test_wrapper"] = [](ui::StageInterface &stage, const ui::ElementPtr &parent, const util::Description &desc) -> ui::ElementPtr {
            const ui::ElementPtr result = std::make_shared<StageTestWrapper>(stage.addPivot(parent, {.offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f))}));
            stage.registerWrapper(result);
            return result;
        };
        api.stage->addTemplate(nullptr, "stage_tests/wrapper");
        api.stage->updateAndDraw(0.0f);

        ui::ElementPtr x = api.stage->getElementByName("w")->getChildByName("w.x");
        EXPECT_NOT_EQ(std::dynamic_pointer_cast<StageTestWrapper>(x), nullptr);                 // child is the wrapper
        EXPECT_EQ(api.stage->getElementByName("w.x"), x);                                       // wrapper kept by parent
        EXPECT_EQ_F(x->getPosition().x, 3.0f);                                                  // inner layout
        EXPECT_EQ_F(x->getPosition().y, 4.0f);                                                  // inner layout
        EXPECT_EQ(StageTestWrapper::destroyed, 0);                                              // nothing released
        x = nullptr;

        api.stage->registerWrapper(std::make_shared<StageTestWrapper>(api.stage->addPivot(nullptr, {})));
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(StageTestWrapper::destroyed, 1);                                              // top level wrapper not kept
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 2);                            // top level inner released

        EXPECT_TRUE(api.stage->removeElementByName("w.x"));
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(StageTestWrapper::destroyed, 2);                                              // removed wrapper released
        EXPECT_EQ(api.stage->getElementByName("w")->getChildByName("w.x"), nullptr);            // removed from parent
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 1);                            // inner released

        api.stage->addTemplate(nullptr, "stage_tests/wrapper", "w2");
        api.stage->getElementByName("w2")->clear();
        api.stage->updateAndDraw(0.0f);
        EXPECT_EQ(StageTestWrapper::destroyed, 3);                                              // cleared wrapper released
        EXPECT_EQ(api.stage->getStatistics().totalElementsCount, 2);                            // two roots left

        api.stage->uiElementMakers.erase("test_wrapper");
        api.stage->clear();
        return true;
    }
}

namespace test {
    class stage_img_button_extension_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<stage_img_button_extension_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _button = api.stage->addExtensionElement(nullptr, ui::extensions::ImgButtonParams {
                .offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}, .textureBase = BASE, .textureOver = OVER, .texturePress = PRESS, .textureDisabled = DISABLED,
                .onPress = [this]() {
                    _presses++;
                }
            });
            _plain = api.stage->addExtensionElement(nullptr, ui::extensions::ImgButtonParams {
                .offsetAndSize = {8.0f, 56.0f, 0.0f, 0.0f}, .textureBase = BASE, .textureOver = OVER, .texturePress = "stage_tests/unknown", .textureDisabled = DISABLED
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ_F(_button->getSize().x, 32.0f);   // base texture
            stage_send_pointer(api, EventType::START, 24.0f, 24.0f);
            EXPECT_EQ_F(_button->getSize().x, 16.0f);   // press texture
            EXPECT_EQ(_presses, 0);                     // no press callback until release
            stage_send_pointer(api, EventType::FINISH, 24.0f, 24.0f);
            EXPECT_EQ_F(_button->getSize().x, 32.0f);   // base texture after release
            EXPECT_EQ(_presses, 1);                     // press callback on release

            _button->setLocked(true);
            EXPECT_EQ_F(_button->getSize().x, 48.0f);   // disabled texture
            stage_send_pointer(api, EventType::START, 24.0f, 24.0f);
            stage_send_pointer(api, EventType::FINISH, 24.0f, 24.0f);
            EXPECT_EQ_F(_button->getSize().x, 48.0f);   // disabled ignores taps
            EXPECT_EQ(_presses, 1);                     // no callback when disabled
            _button->setLocked(false);
            EXPECT_EQ_F(_button->getSize().x, 32.0f);   // base texture after unlock

            EXPECT_EQ_F(_plain->getSize().x, 32.0f);    // base texture
            stage_send_pointer(api, EventType::START, 24.0f, 72.0f);
            EXPECT_EQ_F(_plain->getSize().x, 32.0f);    // unknown press texture: base stays
            stage_send_pointer(api, EventType::FINISH, 24.0f, 72.0f);
            _plain->setLocked(true);
            EXPECT_EQ_F(_plain->getSize().x, 32.0f);    // no callback: no state change on lock
            return true;
        }

    private:
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        static constexpr const char *BASE = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *OVER = "stage_tests/stage_texture";
        static constexpr const char *PRESS = "stage_tests/stage_image_rendering_test_blue";
        static constexpr const char *DISABLED = "stage_tests/stage_img9slice_rendering_test";

        ui::InteractorPtr _button, _plain;
        int _presses = 0;
    };
}

namespace test {
    class stage_draw_order_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_draw_order_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const std::vector<std::uint32_t> greenPixels(24 * 24, 0xff00ff00);
            const ui::ImagePtr earlier = api.stage->addImage(nullptr, {.offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}, .texture = RED});
            const ui::ImagePtr anchored = api.stage->addImage(nullptr, {.offsetAndSize = {8.0f, 56.0f, 0.0f, 0.0f}, .texture = RED});
            _images.push_back(earlier);
            _images.push_back(anchored);
            _images.push_back(api.stage->addImage(earlier, {.texture = BLUE}));
            _images.push_back(api.stage->addImage(anchored, {.anchor = ui::Anchor::BOTTOM_RIGHT, .texture = BLUE}));
            _images.push_back(api.stage->addImage(nullptr, {.offsetAndSize = {16.0f, 16.0f, 0.0f, 0.0f}, .texture = RED}));
            _images.back()->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 24, 24, {greenPixels.data()}));
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t RED_COLOR[] = {255, 0, 0}, GREEN_COLOR[] = {0, 255, 0}, BLUE_COLOR[] = {0, 0, 255};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(12.0f, 12.0f, BLUE_COLOR));      // child over parent
            EXPECT_TRUE(is(36.0f, 12.0f, RED_COLOR));       // parent outside child
            EXPECT_TRUE(is(20.0f, 20.0f, GREEN_COLOR));     // later top-level over earlier's child
            EXPECT_TRUE(is(36.0f, 36.0f, GREEN_COLOR));     // later top-level over earlier
            EXPECT_TRUE(is(36.0f, 84.0f, BLUE_COLOR));      // right-bottom child: inside parent's corner
            EXPECT_TRUE(is(28.0f, 76.0f, BLUE_COLOR));      // right-bottom child: near its left-top
            EXPECT_TRUE(is(20.0f, 76.0f, RED_COLOR));       // right-bottom child: parent left of child
            EXPECT_TRUE(is(28.0f, 68.0f, RED_COLOR));       // right-bottom child: parent above child
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *BLUE = "stage_tests/stage_image_rendering_test_blue";

        std::vector<ui::ImagePtr> _images;
    };
}

namespace test {
    class stage_joystick_thumb_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_joystick_thumb_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.resourceProvider->getOrLoadTexture(RED, [this, stage = api.stage, resources = api.resourceProvider](const foundation::RenderTexturePtr &) {
                resources->getOrLoadTexture(BLUE, [this, stage](const foundation::RenderTexturePtr &) {
                    _moved = stage->addExtensionElement(nullptr, ui::extensions::JoystickParams {.offsetAndSize = {16.0f, 16.0f, 0.0f, 0.0f}, .textureBackground = RED, .textureThumb = BLUE, .maxThumbOffset = 12.0f});
                    _released = stage->addExtensionElement(nullptr, ui::extensions::JoystickParams {.offsetAndSize = {96.0f, 16.0f, 0.0f, 0.0f}, .textureBackground = RED, .textureThumb = BLUE, .maxThumbOffset = 12.0f});
                });
            });
        }
        void updateAndDraw(const API &api) override {
            stage_send_pointer(api, EventType::START, 112.0f, 32.0f);
            stage_send_pointer(api, EventType::MOVE, 112.0f, 60.0f);
            stage_send_pointer(api, EventType::FINISH, 112.0f, 60.0f);
            stage_send_pointer(api, EventType::START, 32.0f, 32.0f);
            stage_send_pointer(api, EventType::MOVE, 132.0f, 32.0f);
            api.stage->updateAndDraw(0.0f);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            stage_send_pointer(api, EventType::FINISH, 132.0f, 32.0f);
            const float s = api.platform->getScreenScale();
            const std::uint8_t RED_COLOR[] = {255, 0, 0}, BLUE_COLOR[] = {0, 0, 255};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(48.0f, 32.0f, BLUE_COLOR));      // moved thumb is clamped to the right
            EXPECT_TRUE(is(28.0f, 32.0f, RED_COLOR));       // background left of center
            EXPECT_TRUE(is(112.0f, 32.0f, BLUE_COLOR));     // released thumb is centered
            EXPECT_TRUE(is(112.0f, 44.0f, RED_COLOR));      // background below center
            return true;
        }

    private:
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *BLUE = "stage_tests/stage_image_rendering_test_blue";

        ui::InteractorPtr _moved, _released;
    };
}

namespace test {
    void registerStageTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(stage_statistics_test);
        REGISTER_UNIT_TEST(stage_child_lifetime_test);
        REGISTER_UNIT_TEST(stage_clear_test);
        REGISTER_UNIT_TEST(stage_element_clear_children_test);
        REGISTER_UNIT_TEST(stage_element_clear_interaction_test);
        REGISTER_UNIT_TEST(stage_interaction_dispatch_order_test);
        REGISTER_UNIT_TEST(stage_interactor_multi_pointer_test);
        REGISTER_UNIT_TEST(stage_joystick_extension_test);
        REGISTER_UNIT_TEST(stage_template_test);
        REGISTER_UNIT_TEST(stage_template_errors_test);
        REGISTER_UNIT_TEST(stage_template_lifetime_test);
        REGISTER_UNIT_TEST(stage_template_remove_test);
        REGISTER_UNIT_TEST(stage_template_override_root_name_test);
        REGISTER_UNIT_TEST(stage_register_wrapper_test);
        REGISTER_STEP_TEST(stage_img_button_extension_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_draw_order_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_joystick_thumb_rendering_test);
    }
}
