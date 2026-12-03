#pragma once
#include "Core/Base.h"

namespace Axiom {
    enum class SamplerAddressMode { Repeat, MirroredRepeat, ClampToEdge, ClampToBorder };

    enum class SamplerFilterMode { Linear, Nearest };

    enum class CompareOp { Never, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, Always };

    class Sampler {
      public:
        Sampler() = default;
        virtual ~Sampler() = default;

        struct CreateInfo {
            SamplerAddressMode adressMode = SamplerAddressMode::Repeat;
            SamplerFilterMode filterMode = SamplerFilterMode::Linear;
            SamplerFilterMode mipmapFilterMode = SamplerFilterMode::Linear;
            bool compareEnable = false;
            CompareOp compareOp = CompareOp::LessEqual;
        };
    };
} // namespace Axiom
