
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

    bool stage_anchor_test(const API &api) {
        const float w = float(api.platform->getScreenWidth()) / api.platform->getScreenScale();
        const float h = float(api.platform->getScreenHeight()) / api.platform->getScreenScale();
        const math::vector2f size = {20.0f, 10.0f};

        ui::TextBlockPtr lt = api.stage->addTextBlock(nullptr, {
            .anchor = ui::Anchor::TOP_LEFT, .offsetAndSize = math::vector4f(math::vector2f{3.0f, 4.0f}, size)
        });
        ui::TextBlockPtr center = api.stage->addTextBlock(nullptr, {
            .anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = math::vector4f(0.0f, 0.0f, size)
        });
        ui::TextBlockPtr rb = api.stage->addTextBlock(nullptr, {
            .anchor = ui::Anchor::BOTTOM_RIGHT, .offsetAndSize = math::vector4f(math::vector2f{3.0f, 4.0f}, size)
        });
        ui::TextBlockPtr outsideRB = api.stage->addTextBlock(nullptr, {
            .offsetAndSize = math::vector4f(math::vector2f{1.0f, 2.0f}, size)
        });
        ui::TextBlockPtr outsideLT = api.stage->addTextBlock(nullptr, {
            .offsetAndSize = math::vector4f(math::vector2f{1.0f, 2.0f}, size)
        });
        outsideRB->setAnchor(lt, ui::Anchor::BOTTOMSIDE_RIGHTSIDE);
        outsideLT->setAnchor(lt, ui::Anchor::TOPSIDE_LEFTSIDE);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(lt->getPosition().x, 3.0f);                                     // left: offset from left
        EXPECT_EQ_F(lt->getPosition().y, 4.0f);                                     // top: offset from top
        EXPECT_EQ_F(center->getPosition().x, std::floor(0.5f * (w - size.x)));     // center
        EXPECT_EQ_F(center->getPosition().y, std::floor(0.5f * (h - size.y)));     // middle
        EXPECT_EQ_F(rb->getPosition().x, w - size.x - 3.0f);                        // right: offset from right
        EXPECT_EQ_F(rb->getPosition().y, h - size.y - 4.0f);                        // bottom: offset from bottom
        EXPECT_EQ_F(outsideRB->getPosition().x, 24.0f);                             // right side of target
        EXPECT_EQ_F(outsideRB->getPosition().y, 16.0f);                             // bottom side of target
        EXPECT_EQ_F(outsideLT->getPosition().x, -18.0f);                            // left side of target
        EXPECT_EQ_F(outsideLT->getPosition().y, -8.0f);                             // top side of target

        lt->setAnchorOffset({5.0f, 6.0f});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(lt->getPosition().x, 5.0f);                                     // new offset applied
        EXPECT_EQ_F(lt->getPosition().y, 6.0f);                                     // new offset applied
        EXPECT_EQ_F(outsideRB->getPosition().x, 26.0f);                             // follows moved target
        EXPECT_EQ_F(outsideRB->getPosition().y, 18.0f);                             // follows moved target
        return true;
    }

    bool stage_anchor_mixed_test(const API &api) {
        const math::vector4f box = math::vector4f(math::vector2f{2.0f, 3.0f}, math::vector2f{11.0f, 7.0f});
        const math::vector4f negative = math::vector4f(math::vector2f{-2.0f, -3.0f}, math::vector2f{11.0f, 7.0f});

        ui::CropPtr parent = api.stage->addCrop(nullptr, {.offsetAndSize = {40.0f, 30.0f, 60.0f, 40.0f}});
        ui::TextBlockPtr topRS = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::TOP_RIGHTSIDE, .offsetAndSize = box});
        ui::TextBlockPtr middleLS = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::MIDDLE_LEFTSIDE, .offsetAndSize = box});
        ui::TextBlockPtr bottomSC = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::BOTTOMSIDE_CENTER, .offsetAndSize = box});
        ui::TextBlockPtr topSR = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::TOPSIDE_RIGHT, .offsetAndSize = box});
        ui::TextBlockPtr bottomLS = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::BOTTOM_LEFTSIDE, .offsetAndSize = box});
        ui::TextBlockPtr topSRNeg = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::TOPSIDE_RIGHT, .offsetAndSize = negative});
        ui::TextBlockPtr middleLSNeg = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::MIDDLE_LEFTSIDE, .offsetAndSize = negative});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(topRS->getPosition().x, 102.0f);        // outside right edge, offset away
        EXPECT_EQ_F(topRS->getPosition().y, 33.0f);         // top: offset from top
        EXPECT_EQ_F(middleLS->getPosition().x, 27.0f);      // outside left edge, offset away
        EXPECT_EQ_F(middleLS->getPosition().y, 49.0f);      // middle floored for odd remainder
        EXPECT_EQ_F(bottomSC->getPosition().x, 66.0f);      // center floored for odd remainder
        EXPECT_EQ_F(bottomSC->getPosition().y, 73.0f);      // outside bottom edge, offset away
        EXPECT_EQ_F(topSR->getPosition().x, 87.0f);         // right: offset from right
        EXPECT_EQ_F(topSR->getPosition().y, 20.0f);         // outside top edge, offset away
        EXPECT_EQ_F(bottomLS->getPosition().x, 27.0f);      // outside left edge, offset away
        EXPECT_EQ_F(bottomLS->getPosition().y, 60.0f);      // bottom: offset from bottom
        EXPECT_EQ_F(topSRNeg->getPosition().x, 91.0f);      // negative offset moves past right
        EXPECT_EQ_F(topSRNeg->getPosition().y, 26.0f);      // negative offset moves inside top edge
        EXPECT_EQ_F(middleLSNeg->getPosition().x, 31.0f);   // negative offset moves inside left edge
        EXPECT_EQ_F(middleLSNeg->getPosition().y, 43.0f);   // negative offset moves middle up
        return true;
    }

    bool stage_anchor_target_rules_test(const API &api) {
        api.platform->setSuppressOutput(true, true);
        const float w = float(api.platform->getScreenWidth()) / api.platform->getScreenScale();
        const float h = float(api.platform->getScreenHeight()) / api.platform->getScreenScale();
        const math::vector4f box = math::vector4f(math::vector2f{1.0f, 2.0f}, math::vector2f{4.0f, 4.0f});

        ui::CropPtr parent = api.stage->addCrop(nullptr, {.offsetAndSize = {40.0f, 30.0f, 60.0f, 40.0f}});
        ui::CropPtr other = api.stage->addCrop(nullptr, {.offsetAndSize = {120.0f, 30.0f, 20.0f, 20.0f}});
        ui::TextBlockPtr top = api.stage->addTextBlock(nullptr, {.offsetAndSize = box});
        ui::TextBlockPtr follower = api.stage->addTextBlock(nullptr, {.offsetAndSize = box});
        ui::TextBlockPtr b = api.stage->addTextBlock(parent, {.anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = box});
        ui::TextBlockPtr a = api.stage->addTextBlock(parent, {.offsetAndSize = box});
        ui::TextBlockPtr cousin = api.stage->addTextBlock(other, {.offsetAndSize = box});
        follower->setAnchor(top, ui::Anchor::BOTTOMSIDE_RIGHTSIDE);
        a->setAnchor(b, ui::Anchor::BOTTOMSIDE_LEFT);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(a->getPosition().x, 70.0f);             // left of sibling target
        EXPECT_EQ_F(a->getPosition().y, 56.0f);             // below sibling target
        EXPECT_EQ_F(follower->getPosition().x, 6.0f);       // right side of top level target
        EXPECT_EQ_F(follower->getPosition().y, 8.0f);       // bottom side of top level target

        a->setAnchor(top, ui::Anchor::TOP_RIGHTSIDE);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(a->getPosition().x, 74.0f);             // top level target rejected, new anchor applied to sibling
        EXPECT_EQ_F(a->getPosition().y, 52.0f);             // top level target rejected, new anchor applied to sibling

        a->setAnchor(cousin, ui::Anchor::BOTTOM_RIGHT);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(a->getPosition().x, 68.0f);             // cousin target rejected, new anchor applied to sibling
        EXPECT_EQ_F(a->getPosition().y, 48.0f);             // cousin target rejected, new anchor applied to sibling

        b->setAnchor(a, ui::Anchor::TOP_LEFT);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(b->getPosition().x, 41.0f);             // cyclic target rejected, new anchor applied to parent
        EXPECT_EQ_F(b->getPosition().y, 32.0f);             // cyclic target rejected, new anchor applied to parent
        EXPECT_EQ_F(a->getPosition().x, 40.0f);             // still follows sibling
        EXPECT_EQ_F(a->getPosition().y, 30.0f);             // still follows sibling

        a->setAnchor(nullptr, ui::Anchor::MIDDLE_LEFTSIDE);
        top = nullptr;
        api.stage->updateAndDraw(0.0f);
        follower->setAnchorOffset({7.0f, 8.0f});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(a->getPosition().x, 35.0f);             // back to parent rect
        EXPECT_EQ_F(a->getPosition().y, 50.0f);             // back to parent rect
        EXPECT_EQ_F(follower->getPosition().x, w + 7.0f);   // released target, relative to screen
        EXPECT_EQ_F(follower->getPosition().y, h + 8.0f);   // released target, relative to screen
        return true;
    }

    bool stage_anchor_follows_resize_test(const API &api) {
        const math::vector2f size = {4.0f, 2.0f};

        ui::Img9SlicePtr slice = api.stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{10.0f, 20.0f}, math::vector2f{40.0f, 30.0f}), .texture = "stage_tests/stage_texture"});
        ui::CropPtr crop = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{100.0f, 20.0f}, math::vector2f{40.0f, 30.0f})});
        ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = {200.0f, 20.0f, 0.0f, 0.0f}, .texture = "stage_tests/stage_texture"});
        ui::TextBlockPtr sliceCenter = api.stage->addTextBlock(slice, {.anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = math::vector4f(0.0f, 0.0f, size)});
        ui::TextBlockPtr sliceRB = api.stage->addTextBlock(slice, {.anchor = ui::Anchor::BOTTOM_RIGHT, .offsetAndSize = math::vector4f(math::vector2f{1.0f, 2.0f}, size)});
        ui::TextBlockPtr sliceLT = api.stage->addTextBlock(slice, {.offsetAndSize = math::vector4f(math::vector2f{3.0f, 4.0f}, size)});
        ui::TextBlockPtr sibling = api.stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{1.0f, 2.0f}, size)});
        sibling->setAnchor(slice, ui::Anchor::BOTTOMSIDE_RIGHTSIDE);
        ui::TextBlockPtr cropRB = api.stage->addTextBlock(crop, {.anchor = ui::Anchor::BOTTOM_RIGHT, .offsetAndSize = math::vector4f(0.0f, 0.0f, size)});
        ui::TextBlockPtr grandchild = api.stage->addTextBlock(cropRB, {.offsetAndSize = math::vector4f(math::vector2f{1.0f, 1.0f}, size)});
        ui::TextBlockPtr imageCenter = api.stage->addTextBlock(image, {.anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = math::vector4f(0.0f, 0.0f, size)});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(sliceRB->getPosition().x, 45.0f);         // right before resize
        EXPECT_EQ_F(sliceRB->getPosition().y, 46.0f);         // bottom before resize
        EXPECT_EQ_F(sibling->getPosition().x, 51.0f);         // right side before resize
        EXPECT_EQ_F(sibling->getPosition().y, 52.0f);         // bottom side before resize

        slice->setSize({60.0f, 50.0f});
        crop->setSize({60.0f, 50.0f});
        image->setSize({32.0f, 32.0f});
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ_F(sliceCenter->getPosition().x, 38.0f);     // center of resized 9-slice
        EXPECT_EQ_F(sliceCenter->getPosition().y, 44.0f);     // middle of resized 9-slice
        EXPECT_EQ_F(sliceRB->getPosition().x, 65.0f);         // right of resized 9-slice
        EXPECT_EQ_F(sliceRB->getPosition().y, 66.0f);         // bottom of resized 9-slice
        EXPECT_EQ_F(sliceLT->getPosition().x, 13.0f);         // left is unchanged
        EXPECT_EQ_F(sliceLT->getPosition().y, 24.0f);         // top is unchanged
        EXPECT_EQ_F(sibling->getPosition().x, 71.0f);         // follows target right edge
        EXPECT_EQ_F(sibling->getPosition().y, 72.0f);         // follows target bottom edge
        EXPECT_EQ_F(cropRB->getPosition().x, 156.0f);         // right of resized crop
        EXPECT_EQ_F(cropRB->getPosition().y, 68.0f);          // bottom of resized crop
        EXPECT_EQ_F(grandchild->getPosition().x, 157.0f);     // follows moved parent
        EXPECT_EQ_F(grandchild->getPosition().y, 69.0f);      // follows moved parent
        EXPECT_EQ_F(imageCenter->getPosition().x, 214.0f);    // center of resized image
        EXPECT_EQ_F(imageCenter->getPosition().y, 35.0f);     // middle of resized image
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

    bool stage_interactor_action_handler_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string calls, states;
        math::vector2f point = {0.0f, 0.0f};

        ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = {10.0f, 20.0f, 0.0f, 0.0f}, .texture = "stage_tests/stage_texture"});
        image->setActionHandler([&](ui::Action action, float x, float y) {
            calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
            point = {x, y};
        });
        image->setStateHandler([&](bool locked) {
            states += locked ? "L" : "U";
        });
        api.stage->updateAndDraw(0.0f);

        const float cx = 10.0f + 0.5f * image->getSize().x;
        const float cy = 20.0f + 0.5f * image->getSize().y;

        const math::vector2f press = stage_send_pointer(api, EventType::START, cx, cy);
        EXPECT_EQ(calls, "P");              // press inside
        EXPECT_EQ_F(point.x, press.x);      // press x
        EXPECT_EQ_F(point.y, press.y);      // press y
        const math::vector2f move = stage_send_pointer(api, EventType::MOVE, 2.0f, 3.0f);
        EXPECT_EQ(calls, "PM");             // move outside after press
        EXPECT_EQ_F(point.x, move.x);       // move x
        EXPECT_EQ_F(point.y, move.y);       // move y
        const math::vector2f release = stage_send_pointer(api, EventType::FINISH, 4.0f, 5.0f);
        EXPECT_EQ(calls, "PMR");            // release outside after press
        EXPECT_EQ_F(point.x, release.x);    // release x
        EXPECT_EQ_F(point.y, release.y);    // release y

        calls.clear();
        stage_send_pointer(api, EventType::START, 9.0f, cy);
        stage_send_pointer(api, EventType::MOVE, cx, cy);
        stage_send_pointer(api, EventType::FINISH, cx, cy);
        EXPECT_TRUE(calls.empty());         // press outside: no move/release

        image->setLocked(true);
        image->setLocked(true);
        EXPECT_EQ(states, "L");             // state handler once per change
        stage_send_pointer(api, EventType::START, cx, cy);
        stage_send_pointer(api, EventType::MOVE, cx, cy);
        stage_send_pointer(api, EventType::FINISH, cx, cy);
        EXPECT_TRUE(calls.empty());         // locked: no actions

        image->setLocked(false);
        EXPECT_EQ(states, "LU");            // unlocked
        stage_send_pointer(api, EventType::START, cx, cy);
        stage_send_pointer(api, EventType::FINISH, cx, cy);
        EXPECT_EQ(calls, "PR");             // actions restored
        return true;
    }

    bool stage_interactor_active_area_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string calls;

        ui::Img9SlicePtr slice = api.stage->addImg9Slice(nullptr, {
            .offsetAndSize = math::vector4f(math::vector2f{10.0f * u, 20.0f * u}, math::vector2f{40.0f * u, 20.0f * u}), .texture = "stage_tests/stage_texture", .activeAreaOffsetAndRadius = math::vector2f(5.0f * u, 3.0f * u)
        });
        slice->setActionHandler([&](ui::Action action, float x, float y) {
            calls += action == ui::Action::PRESS ? "P" : "R";
        });
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            calls.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return calls;
        };

        EXPECT_EQ(tap(30.0f, 30.0f), "PR");     // center
        EXPECT_EQ(tap(13.0f, 30.0f), "PR");     // left edge within radius
        EXPECT_EQ(tap(11.0f, 30.0f), "");       // left edge beyond radius
        EXPECT_EQ(tap(47.0f, 30.0f), "PR");     // right edge within radius
        EXPECT_EQ(tap(49.0f, 30.0f), "");       // right edge beyond radius
        EXPECT_EQ(tap(30.0f, 37.0f), "PR");     // bottom edge within radius
        EXPECT_EQ(tap(30.0f, 39.0f), "");       // bottom edge beyond radius
        EXPECT_EQ(tap(14.0f, 24.0f), "PR");     // top-left corner within radius
        EXPECT_EQ(tap(12.0f, 22.0f), "");       // top-left corner beyond radius
        EXPECT_EQ(tap(46.0f, 36.0f), "PR");     // bottom-right corner within radius
        EXPECT_EQ(tap(48.0f, 38.0f), "");       // bottom-right corner beyond radius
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

    bool stage_interactor_lock_during_press_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string calls;

        ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = {10.0f, 20.0f, 0.0f, 0.0f}, .texture = "stage_tests/stage_texture"});
        image->setSize({16.0f, 16.0f});
        image->setActionHandler([&](ui::Action action, float x, float y) {
            calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
        });
        api.stage->updateAndDraw(0.0f);

        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        image->setLocked(true);
        stage_send_pointer(api, EventType::MOVE, 19.0f, 29.0f);
        EXPECT_EQ(calls, "P");          // locked after press: no move
        image->setLocked(false);
        stage_send_pointer(api, EventType::MOVE, 2.0f, 3.0f);
        stage_send_pointer(api, EventType::FINISH, 2.0f, 3.0f);
        EXPECT_EQ(calls, "PMR");        // unlocked during press: move and release without new press

        calls.clear();
        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        image->setLocked(true);
        stage_send_pointer(api, EventType::MOVE, 19.0f, 29.0f);
        stage_send_pointer(api, EventType::FINISH, 19.0f, 29.0f);
        EXPECT_EQ(calls, "P");          // locked: no move and release
        image->setLocked(false);
        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        stage_send_pointer(api, EventType::FINISH, 18.0f, 28.0f);
        EXPECT_EQ(calls, "PPR");        // free after finish while locked
        return true;
    }

    bool stage_interactor_handler_change_during_press_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string first, second, states;

        const auto handler = [](std::string &calls) {
            return [&calls](ui::Action action, float x, float y) {
                calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
            };
        };
        const auto addImage = [&](float x) {
            ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = {x, 20.0f, 0.0f, 0.0f}, .texture = "stage_tests/stage_texture"});
            image->setSize({16.0f, 16.0f});
            return image;
        };
        ui::ImagePtr image = addImage(10.0f);
        ui::ImagePtr bare = addImage(40.0f);
        image->setActionHandler(handler(first));
        api.stage->updateAndDraw(0.0f);

        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        image->setActionHandler(handler(second));
        stage_send_pointer(api, EventType::MOVE, 19.0f, 29.0f);
        stage_send_pointer(api, EventType::FINISH, 19.0f, 29.0f);
        EXPECT_EQ(first, "P");          // replaced handler gets no move/release
        EXPECT_EQ(second, "MR");        // new handler gets move/release

        second.clear();
        stage_send_pointer(api, EventType::START, 48.0f, 28.0f);
        bare->setActionHandler(handler(second));
        stage_send_pointer(api, EventType::MOVE, 49.0f, 29.0f);
        stage_send_pointer(api, EventType::FINISH, 49.0f, 29.0f);
        EXPECT_EQ(second, "MR");        // press without handler is captured

        bare->setLocked(true);
        bare->setStateHandler([&](bool locked) { states += locked ? "L" : "U"; });
        EXPECT_EQ(states, "L");         // state handler on locked image called immediately
        image->setStateHandler([&](bool locked) { states += locked ? "L" : "U"; });
        EXPECT_EQ(states, "L");         // state handler on unlocked image not called

        second.clear();
        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        stage_send_pointer(api, EventType::CANCEL, 2.0f, 3.0f);
        EXPECT_EQ(second, "PR");        // cancel ends press with release

        second.clear();
        stage_send_pointer(api, EventType::HOVER, 18.0f, 28.0f);
        stage_send_pointer(api, EventType::WHEEL, 18.0f, 28.0f);
        EXPECT_TRUE(second.empty());    // hover and wheel over idle image: no action
        return true;
    }

    bool stage_crop_interaction_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        std::string calls;

        ui::CropPtr crop = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{10.0f, 20.0f}, math::vector2f{16.0f, 16.0f})});
        ui::ImagePtr image = api.stage->addImage(crop, {.texture = "stage_tests/stage_texture"});
        image->setSize({32.0f, 32.0f});
        image->setActionHandler([&](ui::Action action, float x, float y) {
            calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
        });
        api.stage->updateAndDraw(0.0f);

        stage_send_pointer(api, EventType::START, 34.0f, 44.0f);
        stage_send_pointer(api, EventType::FINISH, 34.0f, 44.0f);
        EXPECT_TRUE(calls.empty());     // press outside crop is not passed

        stage_send_pointer(api, EventType::START, 18.0f, 28.0f);
        stage_send_pointer(api, EventType::MOVE, 34.0f, 44.0f);
        stage_send_pointer(api, EventType::FINISH, 34.0f, 44.0f);
        EXPECT_EQ(calls, "PMR");        // move/release outside crop after press inside

        calls.clear();
        crop->setSize({32.0f, 32.0f});
        stage_send_pointer(api, EventType::START, 34.0f, 44.0f);
        stage_send_pointer(api, EventType::FINISH, 34.0f, 44.0f);
        EXPECT_EQ(calls, "PR");         // resized crop covers the point
        return true;
    }

    bool stage_rotated_interactor_hit_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string presses;
        math::vector2f point = {0.0f, 0.0f};

        const auto addImage = [&](const ui::ElementPtr &parent, const math::vector2f &offset, const math::vector2f &size, float radius, const char *name) {
            ui::ImagePtr image = api.stage->addImage(parent, {.offsetAndSize = math::vector4f(offset * u, 0.0f, 0.0f), .texture = "stage_tests/stage_texture", .activeAreaOffsetAndRadius = math::vector2f(0.0f, radius * u)});
            image->setSize(size * u);
            image->setRotation(90.0f);
            image->setActionHandler([&presses, &point, name](ui::Action action, float x, float y) {
                if (action == ui::Action::PRESS) {
                    presses += name;
                    point = {x, y};
                }
            });
            return image;
        };
        ui::ImagePtr single = addImage(nullptr, {100.0f, 100.0f}, {80.0f, 8.0f}, 3.0f, "S");
        ui::ImagePtr parent = api.stage->addImage(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(300.0f, 100.0f) * u, 0.0f, 0.0f), .texture = "stage_tests/stage_texture"});
        parent->setSize(math::vector2f(80.0f, 8.0f) * u);
        parent->setRotation(90.0f);
        ui::ImagePtr child = addImage(parent, {0.0f, 0.0f}, {40.0f, 8.0f}, 0.0f, "C");
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            presses.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return presses;
        };

        EXPECT_EQ(tap(140.0f, 70.0f), "S");     // inside rotated rect, outside unrotated
        EXPECT_EQ(tap(110.0f, 104.0f), "");     // inside unrotated rect only
        EXPECT_EQ(tap(146.0f, 70.0f), "S");     // rotated long edge within radius
        EXPECT_EQ(tap(148.0f, 70.0f), "");      // rotated long edge beyond radius
        EXPECT_EQ(tap(140.0f, 62.0f), "S");     // rotated short edge within radius
        EXPECT_EQ(tap(140.0f, 60.0f), "");      // rotated short edge beyond radius
        EXPECT_EQ(tap(352.0f, 84.0f), "C");     // child rotated by own and parent angles
        EXPECT_EQ(tap(310.0f, 104.0f), "");     // child unrotated position
        EXPECT_EQ(tap(320.0f, 118.0f), "");     // child rotated by own angle only
        EXPECT_EQ(tap(340.0f, 70.0f), "");      // child rotated by parent angle only

        const math::vector2f press = stage_send_pointer(api, EventType::START, 352.0f * u, 84.0f * u);
        stage_send_pointer(api, EventType::FINISH, 352.0f * u, 84.0f * u);
        EXPECT_EQ_F(point.x, press.x);          // x in screen points
        EXPECT_EQ_F(point.y, press.y);          // y in screen points
        return true;
    }

    bool stage_scaled_interactor_hit_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string calls;
        math::vector2f point = {0.0f, 0.0f};

        ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(100.0f, 100.0f) * u, 0.0f, 0.0f), .texture = "stage_tests/stage_texture"});
        image->setSize(math::vector2f(40.0f, 20.0f) * u);
        image->setScale(2.0f);
        image->setActionHandler([&](ui::Action action, float x, float y) {
            calls += action == ui::Action::PRESS ? "P" : action == ui::Action::MOVE ? "M" : "R";
            point = {x, y};
        });
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            calls.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return calls;
        };

        const math::vector2f press = stage_send_pointer(api, EventType::START, 150.0f * u, 125.0f * u);
        EXPECT_EQ(calls, "P");                  // scaled up rect, outside unscaled
        EXPECT_EQ_F(point.x, press.x);          // x in screen points
        EXPECT_EQ_F(point.y, press.y);          // y in screen points
        stage_send_pointer(api, EventType::MOVE, 10.0f * u, 10.0f * u);
        stage_send_pointer(api, EventType::FINISH, 10.0f * u, 10.0f * u);
        EXPECT_EQ(calls, "PMR");                // move/release outside reach pressed element

        image->setScale(0.5f);
        api.stage->updateAndDraw(0.0f);

        EXPECT_EQ(tap(105.0f, 102.0f), "");     // unscaled rect only
        EXPECT_EQ(tap(120.0f, 110.0f), "PR");   // scaled down rect
        return true;
    }

    bool stage_scaled_interactor_active_area_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string presses;

        const auto setup = [&](const ui::InteractorPtr &element, const char *name) {
            element->setScale(2.0f);
            element->setActionHandler([&presses, name](ui::Action action, float x, float y) {
                if (action == ui::Action::PRESS) {
                    presses += name;
                }
            });
        };
        const auto addImage = [&](float y, float offset, float radius, const char *name) {
            ui::ImagePtr image = api.stage->addImage(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(100.0f, y) * u, 0.0f, 0.0f), .texture = "stage_tests/stage_texture", .activeAreaOffsetAndRadius = math::vector2f(offset * u, radius * u)});
            image->setSize(math::vector2f(40.0f, 20.0f) * u);
            setup(image, name);
            return image;
        };
        ui::ImagePtr radius = addImage(100.0f, 0.0f, 4.0f, "R");
        ui::ImagePtr offset = addImage(200.0f, 5.0f, 0.0f, "O");
        ui::Img9SlicePtr slice = api.stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(300.0f, 100.0f) * u, math::vector2f(40.0f, 20.0f) * u), .texture = "stage_tests/stage_texture"});
        slice->setRotation(90.0f);
        setup(slice, "S");
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            presses.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return presses;
        };

        EXPECT_EQ(tap(166.0f, 110.0f), "R");    // scaled radius covers 8 points
        EXPECT_EQ(tap(170.0f, 110.0f), "");     // beyond scaled radius
        EXPECT_EQ(tap(92.0f, 210.0f), "O");     // left edge inside scaled offset
        EXPECT_EQ(tap(88.0f, 210.0f), "");      // left edge within 10 points of scaled offset
        EXPECT_EQ(tap(120.0f, 202.0f), "O");    // top edge inside scaled offset
        EXPECT_EQ(tap(120.0f, 198.0f), "");     // top edge within 10 points of scaled offset
        EXPECT_EQ(tap(320.0f, 145.0f), "S");    // rotated and scaled rect
        EXPECT_EQ(tap(338.0f, 75.0f), "S");     // rotated and scaled rect corner
        EXPECT_EQ(tap(350.0f, 110.0f), "");     // scaled unrotated rect only
        EXPECT_EQ(tap(320.0f, 155.0f), "");     // beyond rotated and scaled rect
        return true;
    }

    bool stage_inherited_transform_hit_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string presses;

        ui::PivotPtr parent = api.stage->addPivot(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(200.0f, 100.0f) * u, 0.0f, 0.0f)});
        parent->setRotation(90.0f);
        parent->setScale(0.5f);
        ui::ImagePtr child = api.stage->addImage(parent, {.offsetAndSize = math::vector4f(math::vector2f(20.0f, 0.0f) * u, 0.0f, 0.0f), .texture = "stage_tests/stage_texture"});
        child->setSize(math::vector2f(40.0f, 20.0f) * u);
        child->setActionHandler([&](ui::Action action, float x, float y) {
            presses += action == ui::Action::PRESS ? "P" : "";
        });
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            presses.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return presses;
        };

        EXPECT_EQ_F(child->getPosition().x, 220.0f * u);    // untransformed position: x
        EXPECT_EQ_F(child->getPosition().y, 100.0f * u);    // untransformed position: y
        EXPECT_EQ_F(child->getSize().x, 40.0f * u);         // own size: x
        EXPECT_EQ_F(child->getSize().y, 20.0f * u);         // own size: y
        EXPECT_EQ(tap(195.0f, 120.0f), "P");                // rotated and scaled by parent
        EXPECT_EQ(tap(195.0f, 105.0f), "");                 // before scaled offset
        EXPECT_EQ(tap(195.0f, 135.0f), "");                 // beyond scaled length
        EXPECT_EQ(tap(185.0f, 120.0f), "");                 // beyond scaled width
        EXPECT_EQ(tap(240.0f, 110.0f), "");                 // untransformed position
        return true;
    }

    bool stage_scaled_crop_interaction_test(const API &api) {
        api.platform->setSuppressOutput(true, false);
        using EventType = foundation::PlatformPointerEventArgs::EventType;
        const float u = 1.0f / api.platform->getScreenScale();
        std::string presses;

        ui::CropPtr crop = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f(100.0f, 100.0f) * u, math::vector2f(20.0f, 20.0f) * u)});
        crop->setScale(2.0f);
        ui::ImagePtr image = api.stage->addImage(crop, {.texture = "stage_tests/stage_texture"});
        image->setSize(math::vector2f(40.0f, 40.0f) * u);
        image->setActionHandler([&](ui::Action action, float x, float y) {
            presses += action == ui::Action::PRESS ? "P" : "";
        });
        api.stage->updateAndDraw(0.0f);

        const auto tap = [&](float x, float y) {
            presses.clear();
            stage_send_pointer(api, EventType::START, x * u, y * u);
            stage_send_pointer(api, EventType::FINISH, x * u, y * u);
            return presses;
        };

        EXPECT_EQ(tap(95.0f, 95.0f), "P");      // scaled crop: left-top
        EXPECT_EQ(tap(125.0f, 125.0f), "P");    // scaled crop: right-bottom, outside unscaled
        EXPECT_EQ(tap(135.0f, 125.0f), "");     // image outside scaled crop
        EXPECT_EQ(tap(85.0f, 95.0f), "");       // outside scaled crop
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
}

namespace test {
    class stage_pivot_screen_world_position_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<stage_pivot_screen_world_position_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({45.0f, 45.0f, 45.0f}, {0.0f, 0.0f, 0.0f});
            _screen = api.stage->addPivot(nullptr, {.offsetAndSize = {7.0f, 8.0f, 0.0f, 0.0f}});
            _screen->setWorldPosition(WORLD_POSITION);
            _screen->setScreenPosition({30.0f, 40.0f});
            _world = api.stage->addPivot(nullptr, {});
            _world->setScreenPosition({30.0f, 40.0f});
            _world->setWorldPosition(WORLD_POSITION);
            _screenChild = api.stage->addPivot(_screen, {.offsetAndSize = {1.0f, 2.0f, 0.0f, 0.0f}});
            _worldChild = api.stage->addPivot(_world, {.offsetAndSize = {1.0f, 2.0f, 0.0f, 0.0f}});
        }
        bool testResult(const API &api) override {
            const math::vector2f expected = api.scene->getScreenCoordinates(WORLD_POSITION) / api.platform->getScreenScale();

            EXPECT_EQ_F(_screen->getPosition().x, 30.0f);                                   // last set screen position wins: x
            EXPECT_EQ_F(_screen->getPosition().y, 40.0f);                                   // last set screen position wins: y
            EXPECT_EQ_F(_screenChild->getPosition().x, 31.0f);                              // child of screen pivot: x
            EXPECT_EQ_F(_screenChild->getPosition().y, 42.0f);                              // child of screen pivot: y
            EXPECT_LT(std::fabs(_world->getPosition().x - expected.x), 0.01f);              // last set world position wins: x
            EXPECT_LT(std::fabs(_world->getPosition().y - expected.y), 0.01f);              // last set world position wins: y
            EXPECT_LT(std::fabs(_worldChild->getPosition().x - expected.x - 1.0f), 0.01f);  // child of world pivot: x
            EXPECT_LT(std::fabs(_worldChild->getPosition().y - expected.y - 2.0f), 0.01f);  // child of world pivot: y
            return true;
        }

    private:
        const math::vector3f WORLD_POSITION = {3.0f, 2.0f, -1.0f};
        ui::PivotPtr _screen, _world, _screenChild, _worldChild;
    };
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
    template<bool EMPTY> class stage_text_line_size_test_base : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<stage_text_line_size_test_base<EMPTY>>();
        }
        void init(const API &api) override {
            _line = api.stage->addTextLine(nullptr, {.offsetAndSize = {3.0f, 4.0f, 0.0f, 0.0f}, .fontSize = FONT_SIZE});
            _next = api.stage->addTextBlock(nullptr, {});
            _next->setAnchor(_line, ui::Anchor::TOP_RIGHTSIDE);
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this]() {
                _line->setText(TEXT);
            });
        }
        bool testResult(const API &api) override {
            const math::vector2f expected = api.fontAtlasProvider->getTextWidth(TEXT, FONT_SIZE);
            EXPECT_EQ(expected.x > 0.0f, !EMPTY);                       // width only for non-empty text
            EXPECT_EQ_F(_line->getSize().x, expected.x);                // line width is text width
            EXPECT_EQ_F(_line->getSize().y, float(FONT_SIZE));          // line height is font size
            EXPECT_EQ_F(_next->getPosition().x, 3.0f + expected.x);     // anchored element follows line size
            EXPECT_TRUE(EMPTY || _line->getTexture() != nullptr);       // font atlas texture
            return true;
        }

    private:
        static constexpr const char *TEXT = EMPTY ? "" : "Size";
        static constexpr std::uint8_t FONT_SIZE = 16;

        ui::TextLinePtr _line;
        ui::TextBlockPtr _next;
    };

    using stage_text_line_empty_size_test = stage_text_line_size_test_base<true>;
    using stage_text_line_size_test = stage_text_line_size_test_base<false>;
}

namespace test {
    class stage_image_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_image_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const std::vector<std::uint32_t> greenPixels(24 * 24, 0xff00ff00);
            _green = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 24, 24, {greenPixels.data()});

            api.resourceProvider->getOrLoadTexture(RED, [this, stage = api.stage, resources = api.resourceProvider](const foundation::RenderTexturePtr &) {
                resources->getOrLoadTexture(BLUE, [this, stage](const foundation::RenderTexturePtr &) {
                    _images.push_back(stage->addImage(nullptr, {.offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}, .texture = RED}));
                    _images.push_back(stage->addImage(nullptr, {.offsetAndSize = {56.0f, 8.0f, 0.0f, 0.0f}, .texture = RED}));
                    _images.push_back(stage->addImage(nullptr, {.offsetAndSize = {8.0f, 56.0f, 0.0f, 0.0f}, .texture = RED}));
                    _images.push_back(stage->addImage(nullptr, {.offsetAndSize = {56.0f, 56.0f, 0.0f, 0.0f}, .texture = RED}));
                    _images[1]->setSize({16.0f, 16.0f});
                    _images[2]->setTexture(_green);
                    _images[3]->setTexture(BLUE);
                });
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0}, GREEN_COLOR[] = {0, 255, 0}, BLUE_COLOR[] = {0, 0, 255};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(24.0f, 24.0f, RED_COLOR));       // texture size image: inside
            EXPECT_TRUE(is(44.0f, 24.0f, bg));              // texture size image: right
            EXPECT_TRUE(is(24.0f, 44.0f, bg));              // texture size image: bottom

            EXPECT_TRUE(is(64.0f, 16.0f, RED_COLOR));       // resized image: inside
            EXPECT_TRUE(is(76.0f, 16.0f, bg));              // resized image: right
            EXPECT_TRUE(is(64.0f, 28.0f, bg));              // resized image: bottom

            EXPECT_TRUE(is(20.0f, 68.0f, GREEN_COLOR));     // texture object image: inside
            EXPECT_TRUE(is(36.0f, 68.0f, bg));              // texture object image: right
            EXPECT_TRUE(is(20.0f, 84.0f, bg));              // texture object image: bottom

            EXPECT_TRUE(is(64.0f, 64.0f, BLUE_COLOR));      // texture path image: inside
            EXPECT_TRUE(is(76.0f, 64.0f, bg));              // texture path image: right
            EXPECT_TRUE(is(64.0f, 76.0f, bg));              // texture path image: bottom
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *BLUE = "stage_tests/stage_image_rendering_test_blue";

        foundation::RenderTexturePtr _green;
        std::vector<ui::ImagePtr> _images;
    };
}

namespace test {
    class stage_crop_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_crop_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.resourceProvider->getOrLoadTexture(RED, [this, stage = api.stage](const foundation::RenderTexturePtr &) {
                _crop = stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 8.0f}, math::vector2f{16.0f, 16.0f})});
                _outer = stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 8.0f}, math::vector2f{24.0f, 24.0f})});
                _inner = stage->addCrop(_outer, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 8.0f}, math::vector2f{24.0f, 24.0f})});
                _images.push_back(stage->addImage(_crop, {.texture = RED}));
                _images.push_back(stage->addImage(_inner, {.texture = RED}));
                _images.push_back(stage->addImage(nullptr, {.offsetAndSize = {104.0f, 8.0f, 0.0f, 0.0f}, .texture = RED}));
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(16.0f, 16.0f, RED_COLOR));       // crop: inside
            EXPECT_TRUE(is(32.0f, 16.0f, bg));              // crop: image cut on the right
            EXPECT_TRUE(is(16.0f, 32.0f, bg));              // crop: image cut on the bottom

            EXPECT_TRUE(is(72.0f, 24.0f, RED_COLOR));       // nested crops: intersection
            EXPECT_TRUE(is(84.0f, 24.0f, bg));              // nested crops: cut by outer on the right
            EXPECT_TRUE(is(72.0f, 36.0f, bg));              // nested crops: cut by outer on the bottom

            EXPECT_TRUE(is(120.0f, 24.0f, RED_COLOR));      // crop rect is restored after crop
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";

        ui::CropPtr _crop, _outer, _inner;
        std::vector<ui::ImagePtr> _images;
    };
}

namespace test {
    class stage_crop_elements_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_crop_elements_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            // Fullscreen quad sampling red texture
            //
            const char *shaderSrc = R"(
                const {
                    m2x2 : float4
                    positionAndArgs : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_uv = vertex_uv;
                    output_position = float4(vertex_position, 0.1, 1.0);
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const float vertexes[] = {
                -1.0f, 1.0f, 0.0f, 0.0f,
                1.0f, 1.0f, 1.0f, 0.0f,
                -1.0f, -1.0f, 0.0f, 1.0f,
                1.0f, -1.0f, 1.0f, 1.0f,
            };
            const std::uint32_t indexes[] = { 0, 1, 2, 2, 1, 3 };
            const math::color RED_FONT = {1.0f, 0.0f, 0.0f, 1.0f};

            _crops.push_back(api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 8.0f}, math::vector2f{20.0f, 16.0f})}));
            _crops.push_back(api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 8.0f}, math::vector2f{20.0f, 16.0f})}));
            _crops.push_back(api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 56.0f}, math::vector2f{16.0f, 16.0f})}));
            _crops.push_back(api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 56.0f}, math::vector2f{16.0f, 16.0f})}));
            _image = api.stage->addImage(nullptr, {.offsetAndSize = {104.0f, 8.0f, 0.0f, 0.0f}, .texture = RED});
            _slice = api.stage->addImg9Slice(_crops[2], {.offsetAndSize = {0.0f, 0.0f, 32.0f, 32.0f}, .texture = RED, .sliceArgs = {8.0f, 8.0f, 8.0f}});
            _custom = api.stage->addImgCustom(_crops[3], {.texture = RED, .layout = LAYOUT, .shaderSource = shaderSrc});
            _custom->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 4, indexes, 6);

            api.fontAtlasProvider->prepareFontAtlas("Wide", FONT_SIZE, 0, [this, stage = api.stage, RED_FONT]() {
                _line = stage->addTextLine(_crops[0], {.fontSize = FONT_SIZE, .fontColor = RED_FONT});
                _block = stage->addTextBlock(_crops[1], {.offsetAndSize = {0.0f, 0.0f, 64.0f, 48.0f}, .fontSize = FONT_SIZE, .fontColor = RED_FONT});
                _line->setText("Wide");
                _block->setText("Wide");
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const float tolerance = 2.0f / s;
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };
            auto redBox = [&](float x0, float y0, float x1, float y1) {
                math::vector4f result = {x1, y1, x0, y0};
                for (std::size_t y = std::size_t(y0 * s); y < std::size_t(y1 * s); y++) {
                    for (std::size_t x = std::size_t(x0 * s); x < std::size_t(x1 * s); x++) {
                        const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                        if (p[0] > 128 && p[1] < 64 && p[2] < 64) {
                            result = {std::min(result.x, x / s), std::min(result.y, y / s), std::max(result.z, (x + 1) / s), std::max(result.w, (y + 1) / s)};
                        }
                    }
                }
                return result;
            };

            const math::vector4f line = redBox(4.0f, 4.0f, 52.0f, 48.0f);
            const math::vector4f block = redBox(52.0f, 4.0f, 100.0f, 48.0f);

            EXPECT_LT(line.x, line.z);                                  // text line is drawn
            EXPECT_LT(std::fabs(line.z - 28.0f), tolerance);            // text line: cut on the right
            EXPECT_LT(std::fabs(line.w - 24.0f), tolerance);            // text line: cut on the bottom

            EXPECT_LT(block.x, block.z);                                // text block is drawn
            EXPECT_LT(std::fabs(block.z - 76.0f), tolerance);           // text block: cut on the right
            EXPECT_LT(std::fabs(block.w - 24.0f), tolerance);           // text block: cut on the bottom

            EXPECT_TRUE(is(16.0f, 64.0f, RED_COLOR));                   // 9-slice: inside
            EXPECT_TRUE(is(28.0f, 64.0f, bg));                          // 9-slice: cut on the right
            EXPECT_TRUE(is(16.0f, 76.0f, bg));                          // 9-slice: cut on the bottom

            EXPECT_TRUE(is(64.0f, 64.0f, RED_COLOR));                   // custom: inside
            EXPECT_TRUE(is(76.0f, 64.0f, bg));                          // custom: cut on the right
            EXPECT_TRUE(is(64.0f, 76.0f, bg));                          // custom: cut on the bottom
            EXPECT_TRUE(is(140.0f, 140.0f, bg));                        // custom: fullscreen quad cut far away

            EXPECT_TRUE(is(128.0f, 32.0f, RED_COLOR));                  // image after crops isn't cut
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr std::uint8_t FONT_SIZE = 24;
        const foundation::InputLayout LAYOUT = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
                {"uv", foundation::InputAttributeFormat::FLOAT2},
            }
        };

        std::vector<ui::CropPtr> _crops;
        ui::ImagePtr _image;
        ui::Img9SlicePtr _slice;
        std::shared_ptr<ui::StageInterface::ImgCustom> _custom;
        ui::TextLinePtr _line;
        ui::TextBlockPtr _block;
    };
}

namespace test {
    class stage_crop_runtime_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_crop_runtime_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _widened = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 8.0f}, math::vector2f{8.0f, 8.0f})});
            _narrowed = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 8.0f}, math::vector2f{24.0f, 24.0f})});
            _outer = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{104.0f, 8.0f}, math::vector2f{16.0f, 16.0f})});
            _outside = api.stage->addCrop(_outer, {.offsetAndSize = math::vector4f(math::vector2f{24.0f, 0.0f}, math::vector2f{16.0f, 16.0f})});
            _pivot = api.stage->addPivot(nullptr, {});
            _pivot->setScreenPosition({8.0f, 56.0f});
            _moved = api.stage->addCrop(_pivot, {.offsetAndSize = {0.0f, 0.0f, 16.0f, 16.0f}});

            for (const ui::CropPtr &crop : {_widened, _narrowed, _outside, _moved}) {
                _images.push_back(api.stage->addImage(crop, {.texture = RED}));
            }
        }
        void updateAndDraw(const API &api) override {
            _widened->setSize({24.0f, 24.0f});
            _narrowed->setSize({8.0f, 8.0f});
            _pivot->setScreenPosition({56.0f, 56.0f});
            api.scene->updateAndDraw(0.0f);
            api.stage->updateAndDraw(0.0f);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(28.0f, 28.0f, RED_COLOR));       // widened crop: grown part is drawn
            EXPECT_TRUE(is(36.0f, 20.0f, bg));              // widened crop: cut on the right
            EXPECT_TRUE(is(20.0f, 36.0f, bg));              // widened crop: cut on the bottom

            EXPECT_TRUE(is(60.0f, 12.0f, RED_COLOR));       // narrowed crop: inside
            EXPECT_TRUE(is(72.0f, 12.0f, bg));              // narrowed crop: cut on the right
            EXPECT_TRUE(is(60.0f, 24.0f, bg));              // narrowed crop: cut on the bottom

            EXPECT_TRUE(is(136.0f, 16.0f, bg));             // crop outside of parent crop: nothing drawn

            EXPECT_TRUE(is(64.0f, 64.0f, RED_COLOR));       // crop moved by pivot: inside
            EXPECT_TRUE(is(76.0f, 64.0f, bg));              // crop moved by pivot: cut on the right
            EXPECT_TRUE(is(64.0f, 76.0f, bg));              // crop moved by pivot: cut on the bottom
            EXPECT_TRUE(is(16.0f, 64.0f, bg));              // crop moved by pivot: old position is empty
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";

        ui::CropPtr _widened, _narrowed, _outer, _outside, _moved;
        ui::PivotPtr _pivot;
        std::vector<ui::ImagePtr> _images;
    };
}

namespace test {
    class stage_inherited_scale_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_inherited_scale_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            // Quad of custom image local rect (0,0)-(8,8) transformed by element constants
            //
            const char *shaderSrc = R"(
                const {
                    m2x2 : float4
                    positionAndArgs : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    float2 screenTransform = float2(2.0, -2.0) / frame_rtBounds.xy;
                    float2 vertexCoord = vertex_position.x * const_m2x2.xy + vertex_position.y * const_m2x2.zw + const_positionAndArgs.xy;
                    output_uv = vertex_uv;
                    output_position = float4(vertexCoord * screenTransform + float2(-1.0, 1.0), 0.1, 1.0);
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const float vertexes[] = {
                0.0f, 0.0f, 0.0f, 0.0f,
                8.0f, 0.0f, 1.0f, 0.0f,
                0.0f, 8.0f, 0.0f, 1.0f,
                8.0f, 8.0f, 1.0f, 1.0f,
            };
            const std::uint32_t indexes[] = { 0, 1, 2, 2, 1, 3 };

            _pivots.push_back(api.stage->addPivot(nullptr, {.offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}}));
            _pivots.push_back(api.stage->addPivot(nullptr, {.offsetAndSize = {8.0f, 72.0f, 0.0f, 0.0f}}));
            _crop = api.stage->addCrop(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{104.0f, 16.0f}, math::vector2f{16.0f, 16.0f})});
            _pivots[0]->setScale(2.0f);
            _pivots[1]->setScale(2.0f);
            _crop->setScale(2.0f);
            _child = api.stage->addImage(_pivots[0], {.offsetAndSize = {10.0f, 10.0f, 0.0f, 0.0f}, .texture = BLUE});
            _cropped = api.stage->addImage(_crop, {.offsetAndSize = {0.0f, 0.0f, 32.0f, 32.0f}, .texture = RED});
            _custom = api.stage->addImgCustom(_pivots[1], {.texture = RED, .layout = LAYOUT, .shaderSource = shaderSrc});
            _custom->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 4, indexes, 6);
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0}, BLUE_COLOR[] = {0, 0, 255};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(32.0f, 32.0f, BLUE_COLOR));      // child of scaled parent: offset is scaled
            EXPECT_TRUE(is(56.0f, 56.0f, BLUE_COLOR));      // child of scaled parent: size is scaled
            EXPECT_TRUE(is(22.0f, 22.0f, bg));              // child of scaled parent: unscaled position is empty
            EXPECT_TRUE(is(64.0f, 40.0f, bg));              // child of scaled parent: right
            EXPECT_TRUE(is(40.0f, 64.0f, bg));              // child of scaled parent: bottom

            EXPECT_TRUE(is(124.0f, 36.0f, RED_COLOR));      // scaled crop: outside unscaled crop
            EXPECT_TRUE(is(132.0f, 24.0f, bg));             // scaled crop: cut on the right
            EXPECT_TRUE(is(112.0f, 44.0f, bg));             // scaled crop: cut on the bottom

            EXPECT_TRUE(is(20.0f, 84.0f, RED_COLOR));       // custom image of scaled parent: inside
            EXPECT_TRUE(is(28.0f, 80.0f, bg));              // custom image of scaled parent: right
            EXPECT_TRUE(is(16.0f, 92.0f, bg));              // custom image of scaled parent: bottom
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *BLUE = "stage_tests/stage_image_rendering_test_blue";
        const foundation::InputLayout LAYOUT = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
                {"uv", foundation::InputAttributeFormat::FLOAT2},
            }
        };

        std::vector<ui::PivotPtr> _pivots;
        ui::CropPtr _crop;
        ui::ImagePtr _child, _cropped;
        std::shared_ptr<ui::StageInterface::ImgCustom> _custom;
    };
}

namespace test {
    class stage_texture_path_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_texture_path_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const math::vector3f sliceArgs = {8.0f, 8.0f, 8.0f};
            _images.push_back(api.stage->addImage(nullptr, {.offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}, .texture = RED}));
            _images.push_back(api.stage->addImage(nullptr, {.offsetAndSize = {56.0f, 8.0f, 0.0f, 0.0f}, .texture = BLUE}));
            _slices.push_back(api.stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 56.0f}, math::vector2f{32.0f, 32.0f}), .texture = RED, .sliceArgs = sliceArgs}));
            _slices.push_back(api.stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 56.0f}, math::vector2f{32.0f, 32.0f}), .texture = BLUE, .sliceArgs = sliceArgs}));
            _images[0]->setTexture(BLUE);
            _images[1]->setTexture(RED);
            _slices[0]->setTexture(BLUE, sliceArgs);
            _slices[1]->setTexture(RED, sliceArgs);
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const std::uint8_t *bg = frame + (foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT - 1) * 4;
            const std::uint8_t RED_COLOR[] = {255, 0, 0}, BLUE_COLOR[] = {0, 0, 255};

            auto is = [&](float x, float y, const std::uint8_t *color) {
                const std::uint8_t *p = frame + (std::size_t(y * s) * foundation::TESTING_RENDER_WIDTH + std::size_t(x * s)) * 4;
                return std::abs(p[0] - color[0]) <= 16 && std::abs(p[1] - color[1]) <= 16 && std::abs(p[2] - color[2]) <= 16;
            };

            EXPECT_TRUE(is(12.0f, 12.0f, BLUE_COLOR));      // image red to blue: new texture
            EXPECT_TRUE(is(32.0f, 32.0f, bg));              // image red to blue: shrunk to blue size
            EXPECT_TRUE(is(60.0f, 12.0f, RED_COLOR));       // image blue to red: new texture
            EXPECT_TRUE(is(84.0f, 36.0f, RED_COLOR));       // image blue to red: grown to red size
            EXPECT_TRUE(is(24.0f, 72.0f, BLUE_COLOR));      // 9-slice red to blue: new texture
            EXPECT_TRUE(is(72.0f, 72.0f, RED_COLOR));       // 9-slice blue to red: new texture
            return true;
        }

    private:
        static constexpr const char *RED = "stage_tests/stage_image_rendering_test_red";
        static constexpr const char *BLUE = "stage_tests/stage_image_rendering_test_blue";

        std::vector<ui::ImagePtr> _images;
        std::vector<ui::Img9SlicePtr> _slices;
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
    class stage_text_block_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_text_block_rendering_test>();
        }
        void init(const API &api) override {
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this, stage = api.stage, fonts = api.fontAtlasProvider]() {
                _blockWidth = fonts->getTextWidth("Wide", FONT_SIZE).x + 2.0f;
                _shortWidth = fonts->getTextWidth("Ab", FONT_SIZE).x;
                const math::vector2f size = {_blockWidth, 2.0f * FONT_SIZE};
                const math::color RED = {1.0f, 0.0f, 0.0f, 1.0f}, GREEN = {0.0f, 1.0f, 0.0f, 1.0f}, BLUE = {0.0f, 0.0f, 1.0f, 1.0f};

                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = RED}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 56.0f}, size), .textAlign = ui::TextAlign::CENTER, .fontSize = FONT_SIZE, .fontColor = GREEN}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 108.0f}, size), .textAlign = ui::TextAlign::RIGHT, .fontSize = FONT_SIZE, .fontColor = BLUE}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{88.0f, 4.0f}, size), .fontSize = FONT_SIZE, .shadowColor = RED, .shadowOffsetAndBlur = {3.0f, 3.0f, 0.0f}}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{88.0f, 56.0f}, size), .fontSize = FONT_SIZE, .fontColor = GREEN}));

                for (const ui::TextBlockPtr &block : _blocks) {
                    block->setText(TEXT);
                }
                _blocks.back()->setText("Ab");
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const float tolerance = 2.0f / s;
            const float F = float(FONT_SIZE);

            auto box = [&](float x0, float y0, float x1, float y1, int channel) {
                math::vector4f result = {x1, y1, x0, y0};
                for (std::size_t y = std::size_t(y0 * s); y < std::size_t(y1 * s); y++) {
                    for (std::size_t x = std::size_t(x0 * s); x < std::size_t(x1 * s); x++) {
                        const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                        const bool white = p[0] > 192 && p[1] > 192 && p[2] > 192;
                        const bool pure = p[channel] > 128 && p[(channel + 1) % 3] < 64 && p[(channel + 2) % 3] < 64;
                        if (channel < 0 ? white : pure) {
                            result = {std::min(result.x, x / s), std::min(result.y, y / s), std::max(result.z, (x + 1) / s), std::max(result.w, (y + 1) / s)};
                        }
                    }
                }
                return result;
            };

            auto line = [&](float x, float y, int index, int channel) {
                const float top = y + 0.2f * F + float(index) * F;
                return box(x, top, x + 80.0f, top + F, channel);
            };

            const math::vector4f left1 = line(4.0f, 4.0f, 0, 0);
            const math::vector4f left2 = line(4.0f, 4.0f, 1, 0);
            const math::vector4f center2 = line(4.0f, 56.0f, 1, 1);
            const math::vector4f right2 = line(4.0f, 108.0f, 1, 2);
            const math::vector4f text = box(84.0f, 0.0f, 164.0f, 108.0f, -1);
            const math::vector4f shadow = box(84.0f, 0.0f, 164.0f, 108.0f, 0);
            const math::vector4f replaced1 = line(84.0f, 56.0f, 0, 1);
            const math::vector4f replaced2 = line(84.0f, 56.0f, 1, 1);

            EXPECT_LT(left1.x, left1.z);                                                                    // first line is drawn
            EXPECT_LT(left2.x, left2.z);                                                                    // wrapped second line is drawn
            EXPECT_LT(left2.z - left2.x, left1.z - left1.x);                                                // second line is shorter
            EXPECT_LT(std::fabs(center2.x - left2.x - 0.5f * (_blockWidth - _shortWidth)), tolerance);      // center align: left
            EXPECT_LT(std::fabs(center2.z - left2.z - 0.5f * (_blockWidth - _shortWidth)), tolerance);      // center align: right
            EXPECT_LT(std::fabs(right2.x - left2.x - (_blockWidth - _shortWidth)), tolerance);              // right align: left
            EXPECT_LT(std::fabs(right2.z - left2.z - (_blockWidth - _shortWidth)), tolerance);              // right align: right

            EXPECT_LT(text.x, text.z);                                                                      // shadowed text is drawn
            EXPECT_LT(std::fabs(shadow.z - text.z - 3.0f), tolerance);                                      // shadow x offset
            EXPECT_LT(std::fabs(shadow.w - text.w - 3.0f), tolerance);                                      // shadow y offset

            EXPECT_LT(std::fabs((replaced1.z - replaced1.x) - (left2.z - left2.x)), tolerance);             // replaced text width
            EXPECT_FALSE(replaced2.x < replaced2.z);                                                        // replaced text has no second line
            return true;
        }

    private:
        static constexpr const char *TEXT = "Wide Ab";
        static constexpr std::uint8_t FONT_SIZE = 24;

        float _blockWidth = 0.0f, _shortWidth = 0.0f;
        std::vector<ui::TextBlockPtr> _blocks;
    };
}

namespace test {
    class stage_text_block_line_breaks_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_text_block_line_breaks_test>();
        }
        void init(const API &api) override {
            api.fontAtlasProvider->prepareFontAtlas(CHARS, FONT_SIZE, 0, [this, stage = api.stage, fonts = api.fontAtlasProvider]() {
                _blockWidth = fonts->getTextWidth("AbAb", FONT_SIZE).x + 2.0f;
                _shortWidth = fonts->getTextWidth("Ab", FONT_SIZE).x;
                const math::vector2f size = {_blockWidth, 3.0f * FONT_SIZE};
                const math::color RED = {1.0f, 0.0f, 0.0f, 1.0f}, GREEN = {0.0f, 1.0f, 0.0f, 1.0f}, BLUE = {0.0f, 0.0f, 1.0f, 1.0f};

                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = RED}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{84.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = GREEN}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 84.0f}, size), .textAlign = ui::TextAlign::CENTER, .fontSize = FONT_SIZE, .fontColor = BLUE}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{84.0f, 84.0f}, size), .textAlign = ui::TextAlign::RIGHT, .fontSize = FONT_SIZE, .fontColor = BLUE}));
                _blocks[0]->setText("Ab\nAb");
                _blocks[1]->setText("Ab\n\nAb");
                _blocks[2]->setText("Wide\nAb");
                _blocks[3]->setText("Wide\nAb");
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const float tolerance = 2.0f / s;
            const float F = float(FONT_SIZE);

            auto line = [&](float x0, float y, int index, int channel) {
                const float y0 = y + 0.2f * F + float(index) * F;
                math::vector4f result = {x0 + 76.0f, y0 + F, x0, y0};
                for (std::size_t y = std::size_t(y0 * s); y < std::size_t((y0 + F) * s); y++) {
                    for (std::size_t x = std::size_t(x0 * s); x < std::size_t((x0 + 76.0f) * s); x++) {
                        const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                        if (p[channel] > 128 && p[(channel + 1) % 3] < 64 && p[(channel + 2) % 3] < 64) {
                            result = {std::min(result.x, x / s), std::min(result.y, y / s), std::max(result.z, (x + 1) / s), std::max(result.w, (y + 1) / s)};
                        }
                    }
                }
                return result;
            };

            const math::vector4f single0 = line(4.0f, 4.0f, 0, 0);
            const math::vector4f single1 = line(4.0f, 4.0f, 1, 0);
            const math::vector4f double0 = line(80.0f, 4.0f, 0, 1);
            const math::vector4f double1 = line(80.0f, 4.0f, 1, 1);
            const math::vector4f double2 = line(80.0f, 4.0f, 2, 1);
            const math::vector4f center1 = line(4.0f, 84.0f, 1, 2);
            const math::vector4f right1 = line(80.0f, 84.0f, 1, 2);
            const float space = _blockWidth - _shortWidth;

            EXPECT_LT(single0.x, single0.z);                                                    // '\n': first line is drawn
            EXPECT_LT(single1.x, single1.z);                                                    // '\n': second line is drawn
            EXPECT_LT(std::fabs(single1.x - single0.x), tolerance);                             // '\n': lines start equally
            EXPECT_LT(std::fabs(single1.z - single0.z), tolerance);                             // '\n': lines end equally

            EXPECT_LT(double0.x, double0.z);                                                    // '\n\n': first line is drawn
            EXPECT_FALSE(double1.x < double1.z);                                                // '\n\n': second line is empty
            EXPECT_LT(double2.x, double2.z);                                                    // '\n\n': third line is drawn
            EXPECT_LT(std::fabs(double2.x - 76.0f - single1.x), tolerance);                     // '\n\n': third line starts at left

            EXPECT_LT(std::fabs(center1.x - single1.x - 0.5f * space), tolerance);              // center align after '\n': left
            EXPECT_LT(std::fabs(center1.z - single1.z - 0.5f * space), tolerance);              // center align after '\n': right
            EXPECT_LT(std::fabs(right1.x - 76.0f - single1.x - space), tolerance);              // right align after '\n': left
            EXPECT_LT(std::fabs(right1.z - 76.0f - single1.z - space), tolerance);              // right align after '\n': right
            return true;
        }

    private:
        static constexpr const char *CHARS = "Ab Wide\n";
        static constexpr std::uint8_t FONT_SIZE = 24;

        float _blockWidth = 0.0f, _shortWidth = 0.0f;
        std::vector<ui::TextBlockPtr> _blocks;
    };
}

namespace test {
    class stage_text_block_wrapping_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_text_block_wrapping_test>();
        }
        void init(const API &api) override {
            api.fontAtlasProvider->prepareFontAtlas(CHARS, FONT_SIZE, 0, [this, stage = api.stage, fonts = api.fontAtlasProvider]() {
                _blockWidth = fonts->getTextWidth("Ab", FONT_SIZE).x + 2.0f;
                const math::vector2f size = {_blockWidth, float(FONT_SIZE)};
                const math::color RED = {1.0f, 0.0f, 0.0f, 1.0f}, GREEN = {0.0f, 1.0f, 0.0f, 1.0f}, BLUE = {0.0f, 0.0f, 1.0f, 1.0f};

                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = RED}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = GREEN}));
                _blocks.push_back(stage->addTextBlock(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{104.0f, 4.0f}, size), .fontSize = FONT_SIZE, .fontColor = BLUE}));
                _blocks[0]->setText("Wide");
                _blocks[1]->setText("Ab Ab Ab");
                _blocks[2]->setText("Ab Ab Ab");
            });
        }
        void updateAndDraw(const API &api) override {
            for (int i = 0; i < 3; i++) {
                api.stage->updateAndDraw(0.0f);
            }
            _blocks[2]->setText("Ab");
            api.scene->updateAndDraw(0.0f);
            api.stage->updateAndDraw(0.0f);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const float tolerance = 2.0f / s;
            const float F = float(FONT_SIZE);

            auto line = [&](float x0, int index, int channel) {
                const float y0 = 4.0f + 0.2f * F + float(index) * F;
                math::vector4f result = {x0 + 48.0f, y0 + F, x0, y0};
                for (std::size_t y = std::size_t(y0 * s); y < std::size_t((y0 + F) * s); y++) {
                    for (std::size_t x = std::size_t(x0 * s); x < std::size_t((x0 + 48.0f) * s); x++) {
                        const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                        if (p[channel] > 128 && p[(channel + 1) % 3] < 64 && p[(channel + 2) % 3] < 64) {
                            result = {std::min(result.x, x / s), std::min(result.y, y / s), std::max(result.z, (x + 1) / s), std::max(result.w, (y + 1) / s)};
                        }
                    }
                }
                return result;
            };

            const math::vector4f split0 = line(4.0f, 0, 0);
            const math::vector4f split1 = line(4.0f, 1, 0);
            const math::vector4f words0 = line(52.0f, 0, 1);
            const math::vector4f words1 = line(52.0f, 1, 1);
            const math::vector4f words2 = line(52.0f, 2, 1);
            const math::vector4f relaid0 = line(100.0f, 0, 2);
            const math::vector4f relaid1 = line(100.0f, 1, 2);
            const math::vector4f relaid2 = line(100.0f, 2, 2);

            EXPECT_LT(split0.x, split0.z);                                      // long word: first part is drawn
            EXPECT_LT(split0.z, 8.0f + _blockWidth + tolerance);                // long word: first part fits the block
            EXPECT_LT(split1.x, split1.z);                                      // long word: rest is on the next line

            EXPECT_LT(words1.x, words1.z);                                      // three words: second line below block height is drawn
            EXPECT_LT(words2.x, words2.z);                                      // three words: third line below block height is drawn
            EXPECT_LT(std::fabs(words1.y - words0.y - F), tolerance);           // three words: second line is font size lower
            EXPECT_LT(std::fabs(words2.y - words1.y - F), tolerance);           // three words: third line is font size lower

            EXPECT_LT(relaid0.x, relaid0.z);                                    // setText later: new text is drawn
            EXPECT_FALSE(relaid1.x < relaid1.z);                                // setText later: old second line is gone
            EXPECT_FALSE(relaid2.x < relaid2.z);                                // setText later: old third line is gone
            return true;
        }

    private:
        static constexpr const char *CHARS = "Ab Wide";
        static constexpr std::uint8_t FONT_SIZE = 24;

        float _blockWidth = 0.0f;
        std::vector<ui::TextBlockPtr> _blocks;
    };
}

namespace test {
    class stage_text_line_rendering_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<stage_text_line_rendering_test>();
        }
        void init(const API &api) override {
            api.fontAtlasProvider->prepareFontAtlas("WideAb", FONT_SIZE, 0, [this, stage = api.stage, fonts = api.fontAtlasProvider]() {
                _wideWidth = fonts->getTextWidth("Wide", FONT_SIZE).x;
                _shortWidth = fonts->getTextWidth("Ab", FONT_SIZE).x;
                const math::color RED = {1.0f, 0.0f, 0.0f, 1.0f}, GREEN = {0.0f, 1.0f, 0.0f, 1.0f}, BLUE = {0.0f, 0.0f, 1.0f, 1.0f};

                _lines.push_back(stage->addTextLine(nullptr, {.offsetAndSize = {8.0f, 8.0f, 0.0f, 0.0f}, .fontSize = FONT_SIZE, .fontColor = RED}));
                _lines.push_back(stage->addTextLine(nullptr, {.offsetAndSize = {88.0f, 8.0f, 0.0f, 0.0f}, .fontSize = FONT_SIZE, .shadowColor = RED, .shadowOffsetAndBlur = {3.0f, 3.0f, 0.0f}}));
                _lines.push_back(stage->addTextLine(nullptr, {.offsetAndSize = {8.0f, 56.0f, 0.0f, 0.0f}, .fontSize = FONT_SIZE, .fontColor = GREEN}));
                _lines.push_back(stage->addTextLine(nullptr, {.offsetAndSize = {88.0f, 56.0f, 0.0f, 0.0f}, .fontSize = FONT_SIZE, .fontColor = BLUE}));

                for (const ui::TextLinePtr &line : _lines) {
                    line->setText("Wide");
                }
                _lines[2]->setText("Ab");
                _lines[3]->setText("");
            });
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const float s = api.platform->getScreenScale();
            const float tolerance = 2.0f / s;
            const float F = float(FONT_SIZE);

            auto box = [&](float x0, float y0, float x1, float y1, int channel) {
                math::vector4f result = {x1, y1, x0, y0};
                for (std::size_t y = std::size_t(y0 * s); y < std::size_t(y1 * s); y++) {
                    for (std::size_t x = std::size_t(x0 * s); x < std::size_t(x1 * s); x++) {
                        const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                        const bool white = p[0] > 192 && p[1] > 192 && p[2] > 192;
                        const bool pure = p[channel] > 128 && p[(channel + 1) % 3] < 64 && p[(channel + 2) % 3] < 64;
                        if (channel < 0 ? white : pure) {
                            result = {std::min(result.x, x / s), std::min(result.y, y / s), std::max(result.z, (x + 1) / s), std::max(result.w, (y + 1) / s)};
                        }
                    }
                }
                return result;
            };

            const math::vector4f colored = box(0.0f, 0.0f, 80.0f, 48.0f, 0);
            const math::vector4f text = box(80.0f, 0.0f, 160.0f, 48.0f, -1);
            const math::vector4f shadow = box(80.0f, 0.0f, 160.0f, 48.0f, 0);
            const math::vector4f replaced = box(0.0f, 48.0f, 80.0f, 96.0f, 1);
            const math::vector4f empty = box(80.0f, 48.0f, 160.0f, 96.0f, 2);

            EXPECT_LT(colored.x, colored.z);                                // colored text is drawn
            EXPECT_LT(8.0f - tolerance, colored.x);                         // colored text: left bound
            EXPECT_LT(8.0f - tolerance, colored.y);                         // colored text: top bound
            EXPECT_LT(colored.z, 8.0f + _wideWidth + tolerance);            // colored text: right bound
            EXPECT_LT(colored.w, 8.0f + 1.2f * F + tolerance);              // colored text: bottom bound

            EXPECT_LT(text.x, text.z);                                      // shadowed text is drawn
            EXPECT_LT(88.0f - tolerance, text.x);                           // shadowed text: left bound
            EXPECT_LT(8.0f - tolerance, text.y);                            // shadowed text: top bound
            EXPECT_LT(std::fabs(shadow.z - text.z - 3.0f), tolerance);      // shadow x offset
            EXPECT_LT(std::fabs(shadow.w - text.w - 3.0f), tolerance);      // shadow y offset

            EXPECT_LT(replaced.x, replaced.z);                              // replaced text is drawn
            EXPECT_LT(8.0f - tolerance, replaced.x);                        // replaced text: left bound
            EXPECT_LT(replaced.z, 8.0f + _shortWidth + tolerance);          // replaced text: new width
            EXPECT_FALSE(empty.x < empty.z);                                // empty text is not drawn
            return true;
        }

    private:
        static constexpr std::uint8_t FONT_SIZE = 24;

        float _wideWidth = 0.0f, _shortWidth = 0.0f;
        std::vector<ui::TextLinePtr> _lines;
    };
}

namespace test {
    class stage_img9slice_rendering_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<stage_img9slice_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            // 48x48 texture of 16x16 cells, edge cells are 8 bright + 8 dark stripes along the repeat direction, center cell is 8x8 bright + dark rest
            //
            api.resourceProvider->getOrLoadTexture(TEXTURE, [this, stage = api.stage](const foundation::RenderTexturePtr &) {
                const math::vector3f sliceArgs = {12.0f, 12.0f, 16.0f};
                _grown = stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{8.0f, 8.0f}, math::vector2f{64.0f, 64.0f}), .texture = TEXTURE, .sliceArgs = sliceArgs});
                _grown->setSize({136.0f, 72.0f});
                _clamped = stage->addImg9Slice(nullptr, {.offsetAndSize = {8.0f, 88.0f, 0.0f, 0.0f}, .texture = TEXTURE, .sliceArgs = sliceArgs});
                _clamped->setSize({8.0f, 8.0f});
                _hollow = stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{56.0f, 88.0f}, math::vector2f{64.0f, 64.0f}), .texture = TEXTURE, .sliceArgs = sliceArgs, .fill = ui::FillType::NONE});
                _tiled = stage->addImg9Slice(nullptr, {.offsetAndSize = math::vector4f(math::vector2f{160.0f, 8.0f}, math::vector2f{98.0f, 90.0f}), .texture = TEXTURE, .sliceArgs = sliceArgs, .fill = ui::FillType::REPEAT});
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 32;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount < 32;
        }

    private:
        static constexpr const char *TEXTURE = "stage_tests/stage_img9slice_rendering_test";
        ui::Img9SlicePtr _grown, _clamped, _hollow, _tiled;
    };
}

namespace test {
    class stage_img_custom_rendering_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<stage_img_custom_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            // Quad on the left half of the screen sampling 2x1 texture: red, green
            //
            const char *shaderSrc = R"(
                const {
                    m2x2 : float4
                    positionAndArgs : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_uv = vertex_uv;
                    output_position = float4(vertex_position, 0.1, 1.0);
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const float vertexes[] = {
                -1.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 1.0f, 0.0f,
                -1.0f, -1.0f, 0.0f, 1.0f,
                0.0f, -1.0f, 1.0f, 1.0f,
            };
            const std::uint32_t indexes[] = { 0, 1, 2, 2, 1, 3 };

            _invalid = api.stage->addImgCustom(nullptr, {.texture = TEXTURE, .layout = LAYOUT, .shaderSource = "invalid"});
            _img = api.stage->addImgCustom(nullptr, {.texture = TEXTURE, .layout = LAYOUT, .shaderSource = shaderSrc});
            _img->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 4, indexes, 6);
            _img->setDrawHandler([this](ui::StageInterface::ImgCustom &) {
                _drawCount++;
            });
        }
        void updateAndDraw(const API &api) override {
            const std::size_t before = _drawCount;
            api.stage->updateAndDraw(0.0f);
            _drawnOnce = _drawCount == before + 1;
        }
        std::uint8_t getThreshold() const override {
            return 4;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            EXPECT_EQ(_invalid, nullptr);   // invalid shader source
            EXPECT_TRUE(_drawnOnce);        // draw handler once per frame
            return outOfThresholdPixelCount == 0;
        }

    private:
        static constexpr const char *TEXTURE = "stage_tests/stage_custom_texture";
        const foundation::InputLayout LAYOUT = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
                {"uv", foundation::InputAttributeFormat::FLOAT2},
            }
        };

        std::shared_ptr<ui::StageInterface::ImgCustom> _invalid, _img;
        std::size_t _drawCount = 0;
        bool _drawnOnce = false;
    };
}

namespace test {
    class stage_rotation_rendering_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<stage_rotation_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            // 9-slice parent rotated by 30 degrees, 9-slice child at its right-bottom corner rotated by 45 degrees more
            //
            api.resourceProvider->getOrLoadTexture(TEXTURE, [this, stage = api.stage](const foundation::RenderTexturePtr &) {
                const math::vector3f sliceArgs = {12.0f, 12.0f, 16.0f};
                _parent = stage->addImg9Slice(nullptr, {.anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = {0.0f, 0.0f, 128.0f, 64.0f}, .texture = TEXTURE, .sliceArgs = sliceArgs});
                _parent->setRotation(30.0f);
                _child = stage->addImg9Slice(_parent, {.anchor = ui::Anchor::BOTTOM_RIGHT, .offsetAndSize = {0.0f, 0.0f, 48.0f, 48.0f}, .texture = TEXTURE, .sliceArgs = sliceArgs});
                _child->setRotation(45.0f);
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 32;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            EXPECT_EQ(_parent->getRotation(), 30.0f);
            EXPECT_EQ(_child->getRotation(), 45.0f);
            return outOfThresholdPixelCount < 32;
        }

    private:
        static constexpr const char *TEXTURE = "stage_tests/stage_img9slice_rendering_test";
        ui::Img9SlicePtr _parent, _child;
    };
}

namespace test {
    class stage_scale_rendering_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<stage_scale_rendering_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            // 9-slice parent scaled by 1.5 and rotated by 30 degrees, 9-slice child at its right-bottom corner inherits parent scale and is scaled by 0.5 more
            //
            api.resourceProvider->getOrLoadTexture(TEXTURE, [this, stage = api.stage](const foundation::RenderTexturePtr &) {
                const math::vector3f sliceArgs = {12.0f, 12.0f, 16.0f};
                _parent = stage->addImg9Slice(nullptr, {.anchor = ui::Anchor::MIDDLE_CENTER, .offsetAndSize = {0.0f, 0.0f, 128.0f, 64.0f}, .texture = TEXTURE, .sliceArgs = sliceArgs});
                _parent->setScale(1.5f);
                _parent->setRotation(30.0f);
                _child = stage->addImg9Slice(_parent, {.anchor = ui::Anchor::BOTTOM_RIGHT, .offsetAndSize = {0.0f, 0.0f, 48.0f, 48.0f}, .texture = TEXTURE, .sliceArgs = sliceArgs});
                _child->setScale(0.5f);
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 32;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            EXPECT_EQ(_parent->getScale(), 1.5f);
            EXPECT_EQ(_child->getScale(), 0.5f);
            return outOfThresholdPixelCount < 32;
        }

    private:
        static constexpr const char *TEXTURE = "stage_tests/stage_img9slice_rendering_test";
        ui::Img9SlicePtr _parent, _child;
    };
}

namespace test {
    void registerStageTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(stage_statistics_test);
        REGISTER_UNIT_TEST(stage_child_lifetime_test);
        REGISTER_UNIT_TEST(stage_anchor_test);
        REGISTER_UNIT_TEST(stage_anchor_mixed_test);
        REGISTER_UNIT_TEST(stage_anchor_target_rules_test);
        REGISTER_UNIT_TEST(stage_anchor_follows_resize_test);
        REGISTER_UNIT_TEST(stage_clear_test);
        REGISTER_UNIT_TEST(stage_interactor_action_handler_test);
        REGISTER_UNIT_TEST(stage_interactor_active_area_test);
        REGISTER_UNIT_TEST(stage_interaction_dispatch_order_test);
#if defined(PLATFORM_WASM) || defined(PLATFORM_IOS)
        REGISTER_UNIT_TEST(stage_interactor_multi_pointer_test);
#endif
        REGISTER_UNIT_TEST(stage_interactor_lock_during_press_test);
        REGISTER_UNIT_TEST(stage_interactor_handler_change_during_press_test);
        REGISTER_UNIT_TEST(stage_crop_interaction_test);
        REGISTER_UNIT_TEST(stage_rotated_interactor_hit_test);
        REGISTER_UNIT_TEST(stage_scaled_interactor_hit_test);
        REGISTER_UNIT_TEST(stage_scaled_interactor_active_area_test);
        REGISTER_UNIT_TEST(stage_inherited_transform_hit_test);
        REGISTER_UNIT_TEST(stage_scaled_crop_interaction_test);
        REGISTER_UNIT_TEST(stage_joystick_extension_test);
        REGISTER_UNIT_TEST(stage_template_test);
        REGISTER_UNIT_TEST(stage_template_errors_test);
        REGISTER_UNIT_TEST(stage_template_lifetime_test);
        REGISTER_UNIT_TEST(stage_template_remove_test);
        REGISTER_STEP_TEST(stage_pivot_screen_world_position_test);
        REGISTER_STEP_TEST(stage_img_button_extension_test);
        REGISTER_STEP_TEST(stage_text_line_empty_size_test);
        REGISTER_STEP_TEST(stage_text_line_size_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_image_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_crop_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_crop_elements_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_crop_runtime_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_inherited_scale_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_texture_path_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_draw_order_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_joystick_thumb_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_text_block_rendering_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_text_block_line_breaks_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_text_block_wrapping_test);
        REGISTER_PIXEL_TEST("stage_tests", stage_text_line_rendering_test);
        REGISTER_SCREENSHOT_TEST("stage_tests", stage_img9slice_rendering_test);
        REGISTER_SCREENSHOT_TEST("stage_tests", stage_img_custom_rendering_test);
        REGISTER_SCREENSHOT_TEST("stage_tests", stage_rotation_rendering_test);
        REGISTER_SCREENSHOT_TEST("stage_tests", stage_scale_rendering_test);
    }
}
