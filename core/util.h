
#pragma once

namespace core {
    class Easing {
    public:
        enum class Formula {
            INOUT1,
            INOUT2,
            INCUBIC,
            OUTCUBIC,
        };

        Easing(Formula f, float lengthSec);

        float getKoeff() const;

        void goTo_0();
        void goTo_1();
        bool update(float dtSec);
        bool hasReached_0();
        bool hasReached_1();
        bool inProgress() const;

    private:
        float (*_func)(float) = [](float x) { return x; };
        float _length = 0.0f;
        float _koeff = 0.0f;
        bool  _direction = false;
        bool  _reached = false;
    };
}
