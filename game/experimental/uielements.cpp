
#include "uielements.h"
#include "ui/extensions.h"

namespace game {
    UIElementsContext::UIElementsContext(API &&api) : _api(std::move(api)) {
        _img = _api.ui->addImg9Slice(nullptr, ui::StageInterface::Img9SliceParams {
            .anchor = ui::Anchor::TOP_CENTER,
            .offsetAndSize = math::vector4f(0.0f, 50.0f, 600.0f, 150.0f),
            .texture = "ui/textures/img9slice",
            .sliceArgs = math::vector3f(104.0f, 104.0f, 12.0f),
            .fill = ui::FillType::REPEAT
        });
        _button = _api.ui->addExtensionElement(nullptr, ui::extensions::Button9SliceParams {
            .anchor = ui::Anchor::TOP_LEFT,
            .offsetAndSize = math::vector4f(50.0f, 50.0f, 80.0f, 80.0f),
            .textureBase = "ui/textures/btn_slice_base",
            .textureOver = "ui/textures/btn_slice_press",
            .texturePress = "ui/textures/btn_slice_press",
            .sliceArgs = math::vector3f(96.0f, 96.0f, 16.0f)
        });
        _joystick = _api.ui->addExtensionElement(nullptr, ui::extensions::JoystickParams {
            .anchor = ui::Anchor::BOTTOM_RIGHT,
            .offsetAndSize = math::vector4f(50.0f, 50.0f, 0.0f, 0.0f),
            .textureBackground = "ui/textures/joystick_bg_00",
            .textureThumb = "ui/textures/joystick_thumb",
            .maxThumbOffset = 100.0f,
            .onChange = [this](const math::vector2f &direction) {
                //printf("%f %f\n", direction.x, direction.y);
            }
        });
        _imgtest = _api.ui->addTemplate(nullptr, "ui/imgtest");
    }
}
