
#include "util.h"

namespace core {
    Easing::Easing(Formula f, float lengthSec) : _length(lengthSec) {
        if (f == Formula::INOUT1) {
            _func = [](float x) {
                return x * x * (3.0f - 2.0f * x);
            };
        }
        if (f == Formula::INOUT2) {
            _func = [](float x) {
                const float x2 = x * x;
                const float m1x = 1 - x;
                return x2 / (x2 + m1x * m1x);
            };
        }
        if (f == Formula::INCUBIC) {
            _func = [](float x) {
                return x * x * x;
            };
        }
        if (f == Formula::OUTCUBIC) {
            _func = [](float x) {
                const float m1x = 1 - x;
                return 1.0f - m1x * m1x * m1x;
            };
        }
    }

    float Easing::getKoeff() const {
        return _func(_koeff);
    }

    void Easing::goTo_0() {
        _direction = false;
    }

    void Easing::goTo_1() {
        _direction = true;
    }

    bool Easing::update(float dtSec) {
        _reached = false;
        if (_direction) {
            if (_koeff < 1.0f) {
                _koeff += dtSec / _length;
                if (_koeff >= 1.0f) {
                    _koeff = 1.0f;
                    _reached = true;
                }
                return true;
            }
        }
        else {
            if (_koeff > 0.0f) {
                _koeff -= dtSec / _length;
                if (_koeff <= 0.0f) {
                    _koeff = 0.0f;
                    _reached = true;
                }
                return true;
            }
        }
        return false;
    }

    bool Easing::hasReached_0() {
        if (_direction == false && _reached) {
            _reached = false;
            return true;
        }
        return false;
    }

    bool Easing::hasReached_1() {
        if (_direction == true && _reached) {
            _reached = false;
            return true;
        }
        return false;
    }

    bool Easing::inProgress() const {
        return _direction ? _koeff < 1.0f : _koeff > 0.0f;
    }
}
