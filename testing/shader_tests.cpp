
#include "runner.h"
#include "foundation/shader.h"

namespace test {
    bool shader_bad_args_test(const API& api) {
        // Shader should not be crated if attributes are empty and repeat == 0
        //
        const char* shaderSrc0 = R"()";
        const char* shaderSrc1 = R"(
            vssrc {
                output_position = float4(0, 0, 0, 1); 
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout0 = foundation::InputLayout{
            .repeat = 3
        };
        const foundation::InputLayout layout1 = foundation::InputLayout{
            .repeat = 0
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout0, true);
        EXPECT_EQ(shader0, nullptr);
        foundation::RenderShaderPtr shader1 = api.rendering->createShader(shaderSrc1, layout1, true);
        EXPECT_EQ(shader1, nullptr);
        return true;
    }

    bool shader_single_vertex_attribute_test(const API &api) {
        // Whatever vertex geometry comes as is with white color
        //
        const char* shaderSrc = R"(
            vssrc {
                output_position = vertex_mypos1; 
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .attributes = {
                {"mypos1", foundation::InputAttributeFormat::FLOAT4},
            }
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_several_vertex_attributes_test(const API& api) {
        // Several vertex attributes accessible from shader code
        //
        const char* shaderSrc = R"(
            vssrc {
                output_position = float4(vertex_mypos1.xy + vertex_myoffset.xy, vertex_mypos1.zw); 
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .attributes = {
                {"mypos1", foundation::InputAttributeFormat::FLOAT4},
                {"myoffset", foundation::InputAttributeFormat::FLOAT2},
            }
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_ids_accessibility_test(const API& api) {
        // repear_ID, vertex_ID and instance_ID should be always available in shader code
        //
        const char* shaderSrc = R"(
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0); 
                output_position.xy += float2(vertex_ID * 10, instance_ID * 10); 
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 3
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_variable_types_test(const API& api) {
        // float1-4, int1-4, uint1-4 types and basic operations should be available in vertex and fragment code
        //
        const char* shaderSrc = R"(
            vssrc {
                float1 f1 = 0.5;
                float2 f2 = float2(f1, 0.25) * 2.0;
                float3 f3 = float3(f2, f1) + float3(0.1, 0.2, 0.3);
                float4 f4 = float4(f3.xy - f2, f3.z / 2.0, 1.0);
                int1 i1 = repeat_ID + 1;
                int2 i2 = int2(i1, -i1) * 2;
                int3 i3 = int3(i2, i1 % 2) - int3(1, 1, 1);
                int4 i4 = int4(i3, 1) >> 1;
                uint1 u1 = uint1(repeat_ID) & uint1(0x1);
                uint2 u2 = uint2(u1, u1 << uint1(1));
                uint3 u3 = uint3(u2, u1 | uint1(0x2));
                uint4 u4 = uint4(u3, u3.x ^ u3.y);
                output_position = f4 + float4(float1(i4.x), float1(i4.y), float1(u4.x), float1(u4.w)) * 0.1;
            }
            fssrc {
                float1 f1 = 0.5;
                float2 f2 = float2(f1, f1 * 0.5);
                float3 f3 = float3(f2 + float2(0.1, 0.1), f1 - 0.25);
                float4 f4 = float4(f3, 1.0);
                int1 i1 = 3;
                int2 i2 = int2(i1, i1 / 2);
                int3 i3 = int3(i2 + int2(1, 1), i1 * 2);
                int4 i4 = int4(i3, i1 - 1);
                uint1 u1 = uint1(5);
                uint2 u2 = uint2(u1, u1 >> uint1(1));
                uint3 u3 = uint3(u2 & uint2(0x3, 0x3), u1 + uint1(1));
                uint4 u4 = uint4(u3, u3.z - u3.x);
                output_color[0] = f4 * float4(float1(i4.x), float1(i4.w), float1(u4.y), float1(u4.w)) * 0.1;
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_fixed_block_test(const API& api) {
        // 'fixed' block with different configurations should be accessible from shader code
        //
        const char* shaderSrc0 = R"(
            fixed {
                position : float4 = [0.0, 0.0, 0.5, 1.0]
            }
            vssrc {
                output_position = fixed_position;
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const char* shaderSrc1 = R"(
            fixed {
                quad[4] : float4 = [-0.5, 0.5, 0, 0][0.5, 0.5, 1, 0][-0.5, -0.5, 0, 1][0.5, -0.5, 1, 1]
            }
            vssrc {
                output_position = float4(fixed_quad[repeat_ID].xy, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const char* shaderSrc2 = R"(
            fixed {
                lines[4] : float3 =
                    [0, 0, 0][1, 0, 0]
                    [0, 1, 1][1, 1, 1]
                scale : float1 = [0.5]
                offset[2] : float2 = [0.1, 0.1][-0.1, -0.1]
                index[4] : int1 = [0][1][0][1]
                mask : uint2 = [1, 0]
            }
            vssrc {
                float3 position = fixed_lines[repeat_ID] * fixed_scale;
                position.xy += fixed_offset[fixed_index[repeat_ID]] * float1(fixed_mask.x);
                output_position = float4(position, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout);
        EXPECT_NOT_EQ(shader0, nullptr);
        foundation::RenderShaderPtr shader1 = api.rendering->createShader(shaderSrc1, layout);
        EXPECT_NOT_EQ(shader1, nullptr);
        foundation::RenderShaderPtr shader2 = api.rendering->createShader(shaderSrc2, layout);
        EXPECT_NOT_EQ(shader2, nullptr);
        return true;
    }

    bool shader_fixed_matrix_types_test(const API& api) {
        // 'fixed' block should accept matrix3 and matrix4 (single and arrays) usable by '_transform' in vertex and fragment code
        //
        const char* shaderSrc = R"(
            fixed {
                scale : matrix3 = [0.5, 0, 0, 0, 0.5, 0, 0, 0, 1]
                transform : matrix4 = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
                rotations[2] : matrix3 = [1, 0, 0, 0, 1, 0, 0, 0, 1][0, 1, 0, -1, 0, 0, 0, 0, 1]
                tints[2] : matrix4 = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1][0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1]
            }
            vssrc {
                float3 position = _transform(float3(repeat_ID & 0x1, repeat_ID >> 0x1, 0.5), fixed_scale);
                position = _transform(position, fixed_rotations[repeat_ID & 0x1]);
                output_position = _transform(float4(position, 1.0), fixed_transform);
            }
            fssrc {
                float3 rgb = _transform(float3(1.0, 0.5, 0.25), fixed_rotations[1]);
                output_color[0] = _transform(float4(rgb, 1.0), fixed_tints[1]);
                output_color[0] = _transform(output_color[0], fixed_transform);
                output_color[0].rgb = _transform(output_color[0].rgb, fixed_scale);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_fixed_integer_types_test(const API& api) {
        // 'fixed' block accepts int2-4, uint1/3/4 and single-element arrays readable from vertex, fndef and fragment code
        //
        const char* shaderSrc = R"(
            fixed {
                cell : int2 = [1, 2]
                box : int3 = [0, 1, 2]
                ids[2] : int4 = [0, 1, 2, 3][4, 5, 6, 7]
                flag : uint1 = [1]
                bits : uint3 = [1, 2, 4]
                masks[3] : uint4 = [1, 0, 0, 0][0, 1, 0, 0][0, 0, 1, 0]
                one[1] : float4 = [0.5, 0.5, 0.5, 1.0]
            }
            fndef pick(int1 index) -> float4 {
                int4 id = fixed_ids[index & 0x1];
                uint4 mask = fixed_masks[index % 3];
                return float4(float1(id.x + fixed_cell.y), float1(fixed_box.z), float1(mask.y), float1(fixed_bits.x * fixed_flag));
            }
            vssrc {
                int4 id = fixed_ids[repeat_ID & 0x1];
                uint4 mask = fixed_masks[repeat_ID % 3];
                float1 x = float1(id.x + fixed_cell.x + fixed_box.y) * 0.1;
                float1 y = float1(mask.x + fixed_bits.z + fixed_flag) * 0.1;
                output_position = float4(x, y, 0.5, 1.0) * fixed_one[0];
            }
            fssrc {
                int1 index = int1(_fragcoord().x) & 0x1;
                int4 id = fixed_ids[index];
                uint4 mask = fixed_masks[index + 1];
                float4 color = float4(float1(id.w + fixed_cell.x), float1(fixed_box.x), float1(mask.z + fixed_bits.y), float1(fixed_flag));
                output_color[0] = (color + pick(index)) * fixed_one[0];
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 0);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, layout), nullptr);
        return true;
    }

    bool shader_fixed_array_count_mismatch_test(const API& api) {
        // 'fixed' arrays with fewer or more value groups than declared are ill-formed
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1
        };
        const std::string code = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); } fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const std::string sources[] = {
            "fixed { ids[3] : int4 = [0, 1, 2, 3][4, 5, 6, 7] }" + code,
            "fixed { masks[2] : uint4 = [1, 0, 0, 0][0, 1, 0, 0][0, 0, 1, 0] }" + code,
        };
        for (const std::string &src : sources) {
            std::string error;
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src.data(), layout, error);
            EXPECT_EQ(vs.empty(), true);
            EXPECT_EQ(fs.empty(), true);
            EXPECT_EQ(constLength, 0);
            EXPECT_EQ(error, "shader has ill-formed 'fixed' block");
            EXPECT_EQ(api.rendering->createShader(src.data(), layout, true), nullptr);
        }
        return true;
    }

    bool shader_const_block_test(const API& api) {
        // 'const' block allows only float4, int4, uint4, matrix4 types (and arrays of them)
        //
        const char* shaderSrc0 = R"(
            const {
                position : float4
            }
            vssrc {
                output_position = const_position;
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const char* shaderSrc1 = R"(
            const {
                transform : matrix4
                color : float4
                positions[4] : float4
                index : int4
                mask : uint4
            }
            vssrc {
                float4 position = const_positions[(repeat_ID + const_index.x) & 0x3] * float1(const_mask.x);
                output_position = _transform(position, const_transform);
            }
            fssrc {
                output_color[0] = const_color;
            }
        )";
        const char* badShaderSrc0 = R"(
            const {
                position : float3
            }
            vssrc {
                output_position = float4(const_position, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout);
        EXPECT_NOT_EQ(shader0, nullptr);
        foundation::RenderShaderPtr shader1 = api.rendering->createShader(shaderSrc1, layout);
        EXPECT_NOT_EQ(shader1, nullptr);

        foundation::RenderShaderPtr badShader0 = api.rendering->createShader(badShaderSrc0, layout, true);
        EXPECT_EQ(badShader0, nullptr);
        return true;
    }

    bool shader_const_block_length_test(const API& api) {
        // makePlatformShaderSource returns 'const' block length in bytes
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1
        };
        const auto lengthOf = [&layout](const std::string &constBlock, std::string &error) {
            const std::string src = constBlock + " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); } fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
            return std::get<2>(foundation::makePlatformShaderSource(src.data(), layout, error));
        };
        std::string error = "dirty";
        EXPECT_EQ(lengthOf("", error), 0);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(lengthOf("const { color : float4 }", error), 16);
        EXPECT_EQ(lengthOf("const { transform : matrix4 }", error), 64);
        EXPECT_EQ(lengthOf("const { positions[4] : float4 }", error), 64);
        EXPECT_EQ(lengthOf("const { transform : matrix4 color : float4 positions[4] : float4 index : int4 mask : uint4 }", error), 176);
        EXPECT_EQ(error.empty(), true);
        return true;
    }

    bool shader_const_block_arrays_test(const API& api) {
        // 'const' arrays of matrix4, int4 and uint4 are dynamically indexable in vssrc, fssrc and fndef code
        //
        const std::string code = R"(
            fndef maskOf(int1 index) -> uint4 { return const_masks[index & 0x1]; }
            vssrc {
                float4 position = float4(const_tint.xyz, float1(maskOf(repeat_ID).x));
                output_position = _transform(position, const_bones[const_ids[repeat_ID & 0x3].x & 0x7]);
            }
            fssrc {
                int1 index = int1(_fragcoord().x) & 0x7;
                float4 color = _transform(const_tint, const_bones[index]);
                output_color[0] = color * float1(const_ids[index & 0x3].y) * float1(maskOf(index).z);
            }
        )";
        const std::string direct = "const { bones[8] : matrix4 ids[4] : int4 masks[2] : uint4 tint : float4 }" + code;
        const std::string reordered = "const { tint : float4 masks[2] : uint4 ids[4] : int4 bones[8] : matrix4 }" + code;
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        const auto lengthOf = [&layout](const std::string &src) {
            std::string error = "dirty";
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src.data(), layout, error);
            return vs.empty() || fs.empty() || !error.empty() ? -1 : int(constLength);
        };
        const std::string trivial = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); } fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const std::string single = "const { a[1] : matrix4 }" + trivial;
        const std::string integers = "const { b[3] : uint4 c[3] : int4 }" + trivial;

        EXPECT_EQ(lengthOf(direct), 624);
        EXPECT_NOT_EQ(api.rendering->createShader(direct.data(), layout), nullptr);
        EXPECT_EQ(lengthOf(reordered), 624);
        EXPECT_NOT_EQ(api.rendering->createShader(reordered.data(), layout), nullptr);
        EXPECT_EQ(lengthOf(single), 64);
        EXPECT_NOT_EQ(api.rendering->createShader(single.data(), layout), nullptr);
        EXPECT_EQ(lengthOf(integers), 96);
        EXPECT_NOT_EQ(api.rendering->createShader(integers.data(), layout), nullptr);
        return true;
    }

    bool shader_ill_formed_source_result_test(const API& api) {
        // makePlatformShaderSource returns empty sources, zero length and an error for ill-formed shaders
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1
        };
        const char *vssrc = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); }";
        const char *fssrc = " fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const std::string sources[] = {
            std::string("const { color : float3 }") + vssrc + fssrc,
            std::string("const { color : float4 }") + vssrc,
            std::string("fixed { color : float4 [1.0, 1.0, 1.0, 1.0] }") + vssrc + fssrc,
            std::string("fixed { color : float5 = [1.0, 1.0, 1.0, 1.0] }") + vssrc + fssrc,
        };
        for (const std::string &src : sources) {
            std::string error;
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src.data(), layout, error);
            EXPECT_EQ(vs.empty(), true);
            EXPECT_EQ(fs.empty(), true);
            EXPECT_EQ(constLength, 0);
            EXPECT_EQ(error.empty(), false);
        }
        return true;
    }

    bool shader_inout_block_test(const API& api) {
        // 'inout' block passes values from vertex to fragment shader
        //
        const char* shaderSrc0 = R"(
            inout {
                color : float4
            }
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0);
                output_color = float4(1.0, 1.0, 1.0, 1.0);
            }
            fssrc {
                output_color[0] = input_color;
            }
        )";
        const char* shaderSrc1 = R"(
            inout {
                uv : float2
                normal : float3
                alpha : float1
                color : float4
            }
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0);
                output_uv = output_position.xy;
                output_normal = float3(0.0, 0.0, 1.0);
                output_alpha = 0.5;
                output_color = float4(1.0, 1.0, 1.0, 1.0);
            }
            fssrc {
                output_color[0] = float4(input_color.xyz * input_normal * float3(input_uv, 1.0), input_alpha);
            }
        )";
        const char* shaderSrc2 = R"(
            inout {
                index : int1
                color : float4
                mask : uint4
            }
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0);
                output_index = repeat_ID;
                output_color = float4(1.0, 1.0, 1.0, 1.0);
                output_mask = uint4(1, 0, 1, 0);
            }
            fssrc {
                output_color[0] = input_color * float4(float1(input_index), float1(input_mask.x), 1.0, 1.0);
            }
        )";
        const char* badShaderSrc0 = R"(
            inout {
                color : float5
            }
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout);
        EXPECT_NOT_EQ(shader0, nullptr);
        foundation::RenderShaderPtr shader1 = api.rendering->createShader(shaderSrc1, layout);
        EXPECT_NOT_EQ(shader1, nullptr);
        foundation::RenderShaderPtr shader2 = api.rendering->createShader(shaderSrc2, layout);
        EXPECT_NOT_EQ(shader2, nullptr);

        foundation::RenderShaderPtr badShader0 = api.rendering->createShader(badShaderSrc0, layout, true);
        EXPECT_EQ(badShader0, nullptr);
        return true;
    }

    bool shader_inout_block_remaining_types_test(const API& api) {
        // 'inout' block passes int2-4 and uint1-3 members from vertex to fragment shader
        //
        const char* shaderSrc = R"(
            inout {
                i2 : int2
                i3 : int3
                i4 : int4
                u1 : uint1
                u2 : uint2
                u3 : uint3
            }
            vssrc {
                output_position = float4(repeat_ID & 0x1, repeat_ID >> 0x1, 0.1, 1.0);
                output_i2 = int2(1, 2);
                output_i3 = int3(1, 2, 3);
                output_i4 = int4(1, 2, 3, 4);
                output_u1 = uint1(1);
                output_u2 = uint2(1, 2);
                output_u3 = uint3(1, 2, 3);
            }
            fssrc {
                float3 rgb = float3(float1(input_i2.x), float1(input_i3.y), float1(input_i4.w));
                rgb += float3(float1(input_u1), float1(input_u2.y), float1(input_u3.z));
                output_color[0] = float4(rgb, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 0);
        return true;
    }

    bool shader_inout_block_prohibited_types_test(const API& api) {
        // 'inout' block rejects matrices and arrays
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1
        };
        const char *vssrc = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); }";
        const char *fssrc = " fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const std::string sources[] = {
            std::string("inout { m : matrix3 }") + vssrc + fssrc,
            std::string("inout { m : matrix4 }") + vssrc + fssrc,
            std::string("inout { w[2] : float1 }") + vssrc + fssrc,
            std::string("inout { uv : float2 c[2] : float4 }") + vssrc + fssrc,
        };
        for (const std::string &src : sources) {
            std::string error;
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src.data(), layout, error);
            EXPECT_EQ(vs.empty(), true);
            EXPECT_EQ(fs.empty(), true);
            EXPECT_EQ(error, "shader has ill-formed 'inout' block");
        }
        return true;
    }

    bool shader_fndef_block_test(const API& api) {
        // 'fndef' functions are callable from vertex, fragment and other 'fndef' code, '_fragcoord()' is callable in functions called from fragment code
        //
        const char* shaderSrc0 = R"(
            fixed {
                quad[4] : float2 = [-0.5, 0.5][0.5, 0.5][-0.5, -0.5][0.5, -0.5]
            }
            const {
                color : float4
            }
            fndef getPosition(int index, float1 depth) -> float4 {
                return float4(fixed_quad[index], depth, 1.0);
            }
            fndef getColor(float3 rgb) -> float4 {
                return float4(rgb * const_color.rgb * _fragcoord().z, _fragcoord().w);
            }
            fndef getGray(float1 value) -> float4 {
                return getColor(float3(value, value, value));
            }
            vssrc {
                output_position = getPosition(repeat_ID, 0.5);
            }
            fssrc {
                output_color[0] = getGray(0.5) + getColor(float3(0.1, 0.2, 0.3));
            }
        )";
        const char* badShaderSrc0 = R"(
            fndef getColor(float3 rgb) float4 {
                return float4(rgb, 1.0);
            }
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = getColor(float3(1.0, 1.0, 1.0));
            }
        )";
        const char* badShaderSrc1 = R"(
            fndef getColor(float3 rgb) -> float4 {
                return float4(rgb, 1.0);
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout);
        EXPECT_NOT_EQ(shader0, nullptr);

        foundation::RenderShaderPtr badShader0 = api.rendering->createShader(badShaderSrc0, layout, true);
        EXPECT_EQ(badShader0, nullptr);
        foundation::RenderShaderPtr badShader1 = api.rendering->createShader(badShaderSrc1, layout, true);
        EXPECT_EQ(badShader1, nullptr);
        return true;
    }

    bool shader_builtin_functions_test(const API& api) {
        // Global '_' functions are available in vertex and fragment code
        //
        const char* shaderSrc = R"(
            inout {
                uv : float2
                normal : float3
            }
            vssrc {
                float3 a = float3(_sin(0.5), _cos(0.5), _abs(-0.5));
                float3 b = _cross(_norm(a), float3(0.0, 0.0, 1.0));
                float1 k = _sat(_dot(a, b) + _len(b));
                float3 c = _lerp(a, b, k) + _sign(a) * _pow(_abs(a), float3(2.0, 2.0, 2.0));
                float3 d = _min(_floor(c), _frac(c)) + _max(_clamp(c), _step(0.5, c));
                float3 e = _select(d, _smooth(0.0, 1.0, d), repeat_ID > 1);
                float4 tex = _tex2d(0, float2(0.5, 0.5));
                output_position = _transform(float4(e, 1.0), frame_stdVPMatrix) + tex;
                output_uv = output_position.xy;
                output_normal = b;
            }
            fssrc {
                float4 color = _tex2d(1, input_uv) * _tex2d(3, _fragcoord().xy);
                float3 n = _norm(_cross(input_normal, float3(1.0, 0.0, 0.0)));
                if (_dot(n, float3(0.0, 1.0, 0.0)) < 0.0) {
                    _discard();
                }
                output_color[0] = _select(color, float4(n, 1.0), color.a < 0.5);
                output_color[0].rgb = _smooth(float3(0.0, 0.0, 0.0), float3(1.0, 1.0, 1.0), _sat(output_color[0].rgb));
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_texture_types_test(const API& api) {
        // 'fssrc' block can declare types of texture slots, missing slots are 'tex2d'
        //
        const char* shaderSrc0 = R"(
            inout {
                uv : float2
            }
            vssrc {
                output_position = _tex2d(1, float2(0.5, 0.5));
                output_uv = output_position.xy;
            }
            fssrc [tex2d cube] {
                output_color[0] = _tex2d(0, input_uv) + _texcube(1, float3(input_uv, 1.0)) + _tex2d(3, _fragcoord().xy);
            }
        )";
        const char* shaderSrc1 = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [cube] {
                output_color[0] = _texcube(0, float3(0.0, 0.0, 1.0)) * _tex2d(1, _fragcoord().xy);
            }
        )";
        const char* shaderSrc2 = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [] {
                output_color[0] = _tex2d(0, _fragcoord().xy);
            }
        )";
        const char* shaderSrc3 = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [tex2d cube tex2d cube tex2d cube tex2d cube] {
                output_color[0] = _tex2d(6, _fragcoord().xy) + _texcube(7, float3(0.0, 0.0, 1.0));
            }
        )";
        const char* badShaderSrc0 = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [tex2d tex3d] {
                output_color[0] = _tex2d(0, _fragcoord().xy);
            }
        )";
        const char* badShaderSrc1 = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [tex2d cube tex2d cube tex2d cube tex2d cube tex2d] {
                output_color[0] = _tex2d(0, _fragcoord().xy);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader0 = api.rendering->createShader(shaderSrc0, layout);
        EXPECT_NOT_EQ(shader0, nullptr);
        foundation::RenderShaderPtr shader1 = api.rendering->createShader(shaderSrc1, layout);
        EXPECT_NOT_EQ(shader1, nullptr);
        foundation::RenderShaderPtr shader2 = api.rendering->createShader(shaderSrc2, layout);
        EXPECT_NOT_EQ(shader2, nullptr);
        foundation::RenderShaderPtr shader3 = api.rendering->createShader(shaderSrc3, layout);
        EXPECT_NOT_EQ(shader3, nullptr);

        foundation::RenderShaderPtr badShader0 = api.rendering->createShader(badShaderSrc0, layout, true);
        EXPECT_EQ(badShader0, nullptr);
        foundation::RenderShaderPtr badShader1 = api.rendering->createShader(badShaderSrc1, layout, true);
        EXPECT_EQ(badShader1, nullptr);
        return true;
    }

    bool shader_frame_data_test(const API& api) {
        // All frame data variables should be accessible from vertex and fragment code
        //
        const char* shaderSrc = R"(
            vssrc {
                float4 p = float4(0.0, 0.0, 0.5, 1.0);
                p = _transform(p, frame_plmVPMatrix) + _transform(p, frame_stdVPMatrix) + _transform(p, frame_invVPMatrix);
                output_position = p + frame_cameraPosition + frame_cameraDirection + frame_rtBounds;
            }
            fssrc {
                float4 p = float4(_fragcoord().xy, 0.5, 1.0);
                p = _transform(p, frame_plmVPMatrix) + _transform(p, frame_stdVPMatrix) + _transform(p, frame_invVPMatrix);
                output_color[0] = p + frame_cameraPosition + frame_cameraDirection + frame_rtBounds;
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
        EXPECT_NOT_EQ(shader, nullptr);
        return true;
    }

    bool shader_block_errors_test(const API& api) {
        // Ill-formed, misordered, missing or unknown blocks fail shader creation
        //
        const char* uncompletedVssrc = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
        )";
        const char* uncompletedFssrc = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
        )";
        const char* fssrcBeforeVssrc = R"(
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
        )";
        const char* missingVssrc = R"(
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const char* missingFssrc = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
        )";
        const char* unknownBlock = R"(
            unknown {
                position : float4
            }
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        EXPECT_EQ(api.rendering->createShader(uncompletedVssrc, layout, true), nullptr);
        EXPECT_EQ(api.rendering->createShader(uncompletedFssrc, layout, true), nullptr);
        EXPECT_EQ(api.rendering->createShader(fssrcBeforeVssrc, layout, true), nullptr);
        EXPECT_EQ(api.rendering->createShader(missingVssrc, layout, true), nullptr);
        EXPECT_EQ(api.rendering->createShader(missingFssrc, layout, true), nullptr);
        EXPECT_EQ(api.rendering->createShader(unknownBlock, layout, true), nullptr);
        return true;
    }

    bool shader_multiple_output_colors_test(const API& api) {
        // 'fssrc' can write all four 'output_color' targets as whole values and by swizzled components
        //
        const char* wholeSrc = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                output_color[1] = float4(0.0, 1.0, 0.0, 1.0);
                output_color[2] = float4(_fragcoord().xy, 0.0, 1.0);
                output_color[3] = output_color[0] + output_color[1];
            }
        )";
        const char* swizzledSrc = R"(
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc {
                output_color[0].rgb = float3(1.0, 0.5, 0.25);
                output_color[0].a = 1.0;
                output_color[1].xy = _fragcoord().xy;
                output_color[1].zw = float2(0.0, 1.0);
                output_color[2].r = output_color[0].g;
                output_color[2].gba = output_color[1].xzw;
                output_color[3] = output_color[2].wzyx;
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        EXPECT_NOT_EQ(api.rendering->createShader(wholeSrc, layout), nullptr);
        EXPECT_NOT_EQ(api.rendering->createShader(swizzledSrc, layout), nullptr);
        return true;
    }

    bool shader_float_vertex_attribute_formats_test(const API& api) {
        // HALF, FLOAT and normalized formats are read as float types in 'vssrc' code with repeat = 1 and repeat > 1
        //
        const char* shaderSrc = R"(
            vssrc {
                float4 h = float4(vertex_h2, 0.0, 0.0) + vertex_h4;
                float4 f = float4(vertex_f1, vertex_f2, 0.0) + float4(vertex_f3, 1.0) + vertex_f4;
                float4 sn = float4(vertex_s2n, 0.0, 0.0) + vertex_s4n;
                float4 usn = float4(vertex_us2n, 0.0, 0.0) + vertex_us4n;
                output_position = h + f + sn + usn + vertex_b4n;
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        using F = foundation::InputAttributeFormat;
        const std::vector<foundation::InputLayout::Attribute> attributes = {
            {"h2", F::HALF2}, {"h4", F::HALF4},
            {"f1", F::FLOAT1}, {"f2", F::FLOAT2}, {"f3", F::FLOAT3}, {"f4", F::FLOAT4},
            {"s2n", F::SHORT2_NRM}, {"s4n", F::SHORT4_NRM},
            {"us2n", F::USHORT2_NRM}, {"us4n", F::USHORT4_NRM},
            {"b4n", F::BYTE4_NRM},
        };
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 1, .attributes = attributes }), nullptr);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4, .attributes = attributes }), nullptr);
        return true;
    }

    bool shader_integer_vertex_attribute_formats_test(const API& api) {
        // SHORT, USHORT, BYTE4, INT and UINT formats are read as integer types in 'vssrc' code with repeat = 1 and repeat > 1
        //
        const char* shaderSrc = R"(
            vssrc {
                float4 s = float4(float2(vertex_s2), float2(vertex_us2)) + float4(vertex_s4) + float4(vertex_us4) + float4(vertex_b4);
                int4 i = vertex_i4 + int4(vertex_i3, vertex_i1) + int4(vertex_i2, vertex_i2);
                uint4 u = vertex_u4 + uint4(vertex_u3, vertex_u1) + uint4(vertex_u2, vertex_u2);
                output_position = s + float4(i) + float4(u);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        using F = foundation::InputAttributeFormat;
        const std::vector<foundation::InputLayout::Attribute> attributes = {
            {"s2", F::SHORT2}, {"s4", F::SHORT4},
            {"us2", F::USHORT2}, {"us4", F::USHORT4},
            {"b4", F::BYTE4},
            {"i1", F::INT1}, {"i2", F::INT2}, {"i3", F::INT3}, {"i4", F::INT4},
            {"u1", F::UINT1}, {"u2", F::UINT2}, {"u3", F::UINT3}, {"u4", F::UINT4},
        };
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 1, .attributes = attributes }), nullptr);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4, .attributes = attributes }), nullptr);
        return true;
    }

    bool shader_header_blocks_reverse_order_test(const API& api) {
        // 'inout', 'fndef', 'const' and 'fixed' blocks can go in any order before 'vssrc'
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        const std::string fixedBlock = " fixed { quad[4] : float2 = [-0.5, 0.5][0.5, 0.5][-0.5, -0.5][0.5, -0.5] }";
        const std::string constBlock = " const { scale : float4 tint : float4 }";
        const std::string inoutBlock = " inout { color : float4 }";
        const std::string fndefBlock = " fndef getPosition(int index) -> float4 { return float4(fixed_quad[index], 0.5, 1.0) * const_scale; }";
        const std::string codeBlocks = " vssrc { output_position = getPosition(repeat_ID); output_color = const_tint; } fssrc { output_color[0] = input_color; }";
        const std::string usualSrc = fixedBlock + constBlock + inoutBlock + fndefBlock + codeBlocks;
        const std::string reversedSrc = inoutBlock + fndefBlock + constBlock + fixedBlock + codeBlocks;

        std::string error;
        const std::uint32_t usualLength = std::get<2>(foundation::makePlatformShaderSource(usualSrc.data(), layout, error));
        EXPECT_EQ(error.empty(), true);
        const std::uint32_t reversedLength = std::get<2>(foundation::makePlatformShaderSource(reversedSrc.data(), layout, error));
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(usualLength, 32);
        EXPECT_EQ(reversedLength, usualLength);
        EXPECT_NOT_EQ(api.rendering->createShader(reversedSrc.data(), layout), nullptr);
        return true;
    }

    bool shader_header_blocks_repeated_and_empty_test(const API& api) {
        // Empty 'fixed' is accepted; empty 'const'/'inout', repeated blocks and header blocks after 'vssrc' are errors
        //
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1
        };
        const std::string vssrc = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); }";
        const std::string fssrc = " fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const std::string fixedBlock = " fixed { color : float4 = [1.0, 1.0, 1.0, 1.0] }";
        const std::string constBlock = " const { color : float4 }";
        const std::string inoutBlock = " inout { color : float4 }";

        std::string error = "dirty";
        const std::string emptyFixedSrc = " fixed {}" + vssrc + fssrc;
        EXPECT_EQ(std::get<2>(foundation::makePlatformShaderSource(emptyFixedSrc.data(), layout, error)), 0);
        EXPECT_EQ(error.empty(), true);
        EXPECT_NOT_EQ(api.rendering->createShader(emptyFixedSrc.data(), layout), nullptr);

        const std::string badSources[] = {
            " const {}" + vssrc + fssrc,
            " inout {}" + vssrc + fssrc,
            fixedBlock + fixedBlock + vssrc + fssrc,
            constBlock + constBlock + vssrc + fssrc,
            inoutBlock + inoutBlock + vssrc + fssrc,
            vssrc + fixedBlock + fssrc,
            vssrc + constBlock + fssrc,
            vssrc + inoutBlock + fssrc,
            vssrc + vssrc + fssrc,
            vssrc + fssrc + fssrc,
        };
        for (const std::string &src : badSources) {
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src.data(), layout, error);
            EXPECT_EQ(vs.empty(), true);
            EXPECT_EQ(fs.empty(), true);
            EXPECT_EQ(constLength, 0);
            EXPECT_EQ(error.empty(), false);
            EXPECT_EQ(api.rendering->createShader(src.data(), layout, true), nullptr);
        }
        return true;
    }

    bool shader_fndef_body_features_test(const API& api) {
        // 'fndef' bodies can use frame data, '_tex2d', '_' built-ins, nested braces and local variables
        //
        const char* shaderSrc = R"(
            const {
                tint : float4
            }
            fndef toScreen(float3 position) -> float4 {
                return _transform(float4(position, 1.0), frame_stdVPMatrix) + frame_cameraPosition * frame_rtBounds.x;
            }
            fndef getTexel(float2 uv) -> float4 {
                return _tex2d(2, uv) * const_tint;
            }
            fndef shade(float3 normal, float3 light) -> float3 {
                float3 n = _norm(normal);
                float3 result = float3(0.0, 0.0, 0.0);
                if (_dot(n, light) > 0.0) {
                    result = _lerp(n, light, 0.5);
                }
                else {
                    result = _select(n, light, n.x > 0.5);
                }
                for (int i = 0; i < 3; i++) {
                    float1 k = _sat(float1(i) * 0.25);
                    result += float3(k, k, k);
                }
                return result;
            }
            vssrc {
                output_position = toScreen(shade(float3(0.0, 1.0, 0.0), float3(0.0, 0.0, 1.0))) + getTexel(float2(0.5, 0.5));
            }
            fssrc {
                output_color[0] = getTexel(_fragcoord().xy) + toScreen(shade(float3(1.0, 0.0, 0.0), float3(0.0, 0.0, 1.0)));
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 16);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, layout), nullptr);
        return true;
    }

    bool shader_fndef_fragment_only_features_test(const API& api) {
        // 'fndef' using '_texcube' or '_discard' compiles when called only from 'fssrc', although it's emitted into vertex source too
        //
        const char* shaderSrc = R"(
            const {
                level : float4
            }
            fndef getReflection(float3 direction) -> float4 {
                return _texcube(1, _norm(direction));
            }
            fndef clipAlpha(float1 alpha) -> void {
                if (alpha < const_level.x) {
                    _discard();
                }
            }
            vssrc {
                output_position = float4(0.0, 0.0, 0.5, 1.0);
            }
            fssrc [tex2d cube] {
                float4 color = getReflection(float3(_fragcoord().xy, 1.0));
                clipAlpha(color.a);
                output_color[0] = color;
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 16);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, layout), nullptr);
        return true;
    }

    bool shader_fndef_signature_types_test(const API& api) {
        // 'fndef' accepts empty parameter lists and every code type as parameter and return type
        //
        const std::string chain = R"(
                uint4 a = packU4(int3(one(), 2, 3), uint2(uint1(4), uint1(5)), 0.5);
                int3 b = toI3(toI4(a, float3(1.0, 2.0, 3.0), one()), a.xyz, a.w);
                uint1 c = toU1(toU2(toU3(toI2(b, float2(0.5, 0.5), one()), a, a.x), b.xy, a.y), float4(1.0, 1.0, 1.0, 1.0), b.z);
                float4 d = zero() + float4(toF2(toF1(c, toI4(a, float3(0.0, 0.0, 0.0), b.x), 0.25), b.xy, c), 0.0, 1.0);
        )";
        const std::string shaderSrc = R"(
            fndef zero() -> float4 { return float4(0.0, 0.0, 0.0, 0.0); }
            fndef one() -> int1 { return 1; }
            fndef packU4(int3 a, uint2 b, float1 c) -> uint4 { return uint4(uint3(a), b.x + uint1(c)); }
            fndef toI4(uint4 a, float3 b, int1 c) -> int4 { return int4(a) + int4(int3(b), c); }
            fndef toI3(int4 a, uint3 b, uint1 c) -> int3 { return a.xyz + int3(b) * int1(c); }
            fndef toI2(int3 a, float2 b, int1 c) -> int2 { return a.xy + int2(b) * c; }
            fndef toU3(int2 a, uint4 b, uint1 c) -> uint3 { return uint3(uint2(a), c) + b.xyz; }
            fndef toU2(uint3 a, int2 b, uint1 c) -> uint2 { return a.xy * c + uint2(b); }
            fndef toU1(uint2 a, float4 b, int1 c) -> uint1 { return a.x + uint1(b.w) + uint1(c); }
            fndef toF1(uint1 a, int4 b, float1 c) -> float1 { return float1(a) * c + float1(b.x); }
            fndef toF2(float1 a, int2 b, uint1 c) -> float2 { return float2(b) * a + float2(float1(c), 0.0); }
            vssrc {)" + chain + R"(
                output_position = d;
            }
            fssrc {)" + chain + R"(
                output_color[0] = d;
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc.data(), layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 0);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc.data(), layout), nullptr);
        return true;
    }

    bool shader_prefixed_names_after_operators_test(const API& api) {
        // 'output_', 'input_', 'const_' and 'frame_' names are substituted right after operators, but not inside other names
        //
        const char* shaderSrc = R"(
            const {
                level : float4
                mask : int4
            }
            inout {
                uv : float2
                index : int1
                flag : uint1
            }
            fndef getDepth(float1 v) -> float1 {
                return v>0.5?const_level.z:frame_rtBounds.x;
            }
            vssrc {
                output_index = repeat_ID%const_mask.x;
                output_flag = uint1(repeat_ID>const_mask.y)|uint1(repeat_ID<const_mask.z);
                output_uv = (repeat_ID&1)!=0?frame_rtBounds.xy:-frame_rtBounds.zw;
                output_position = float4(output_uv, getDepth(0.5), 1.0);
            }
            fssrc {
                if (!(input_flag>0u)) { _discard(); }
                float1 k = input_uv.x<const_level.x?const_level.y:input_uv.y;
                int1 i = input_index&const_mask.w|input_index^1;
                output_color[0] = float4(k, float1(i), float1(~input_flag&1u), 1.0);
            }
        )";
        const char* localsSrc = R"(
            vssrc {
                float2 myinput_uv = float2(0.5, 0.5);
                float1 lastoutput_value = myinput_uv.x;
                output_position = float4(myinput_uv, lastoutput_value, 1.0);
            }
            fssrc {
                float1 myconst_k = 0.5;
                float1 keyframe_t = myconst_k * 2.0;
                output_color[0] = float4(myconst_k, keyframe_t, 0.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 4
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 32);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, layout), nullptr);

        const auto &[localsVs, localsFs, localsConstLength] = foundation::makePlatformShaderSource(localsSrc, layout, error);
        EXPECT_NOT_EQ(localsVs.find("myinput_uv"), std::string::npos);
        EXPECT_NOT_EQ(localsVs.find("lastoutput_value"), std::string::npos);
        EXPECT_NOT_EQ(localsFs.find("myconst_k"), std::string::npos);
        EXPECT_NOT_EQ(localsFs.find("keyframe_t"), std::string::npos);
        EXPECT_EQ(error.empty(), true);
        EXPECT_NOT_EQ(api.rendering->createShader(localsSrc, layout), nullptr);
        return true;
    }

    bool shader_same_member_name_across_blocks_test(const API& api) {
        // One name shared by a vertex attribute, 'fixed', 'const', 'inout' members, a local variable and a 'fndef' parameter
        //
        const char* shaderSrc = R"(
            fixed {
                color : float4 = [1.0, 1.0, 1.0, 1.0]
            }
            const {
                color : float4
            }
            inout {
                color : float4
            }
            fndef tint(float4 color) -> float4 {
                return color * const_color * fixed_color;
            }
            vssrc {
                float4 color = vertex_color;
                output_color = tint(color) + fixed_color;
                output_position = color * const_color;
            }
            fssrc {
                float4 color = input_color;
                output_color[0] = tint(color) + const_color;
            }
        )";
        const std::vector<foundation::InputLayout::Attribute> attributes = {
            {"color", foundation::InputAttributeFormat::FLOAT4}
        };
        const foundation::InputLayout layout = foundation::InputLayout {
            .repeat = 1,
            .attributes = attributes
        };
        std::string error = "dirty";
        const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(shaderSrc, layout, error);
        EXPECT_EQ(vs.empty(), false);
        EXPECT_EQ(fs.empty(), false);
        EXPECT_EQ(error.empty(), true);
        EXPECT_EQ(constLength, 16);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, layout), nullptr);
        EXPECT_NOT_EQ(api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4, .attributes = attributes }), nullptr);
        return true;
    }

    bool shader_error_messages_test(const API& api) {
        // makePlatformShaderSource reports a specific error text for each failure path
        //
        const std::string vssrc = " vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); }";
        const std::string fssrc = " fssrc { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }";
        const auto errorOf = [](const std::string &src, const foundation::InputLayout &layout = {}) {
            std::string error;
            foundation::makePlatformShaderSource(src.data(), layout, error);
            return error;
        };
        const std::string unexpected = "shader has unexpected block\n";
        const std::string invalidTextures = "shader has invalid texture types in 'fssrc' block";
        const std::string missingBlocks = "shader must have 'vssrc' and 'fssrc' blocks";
        const std::string illFormedConst = "shader has ill-formed 'const' block";

        EXPECT_EQ(errorOf(vssrc + fssrc, foundation::InputLayout { .repeat = 0 }), "layout should either have vertex attributes or repeat > 0");
        EXPECT_EQ(errorOf(" vssrc { output_position = float4(0.0);"), "shader has uncompleted 'vssrc' block");
        EXPECT_EQ(errorOf(vssrc + " fssrc { output_color[0] = float4(1.0);"), "shader has uncompleted 'fssrc' block");
        EXPECT_EQ(errorOf(vssrc + fssrc + " fndef f(float a) -> float { return a;"), "shader has uncompleted 'fndef' block");
        EXPECT_EQ(errorOf(" fndef f(float a) float { return a; }" + vssrc + fssrc), "shader has invalid 'fndef' block");
        EXPECT_EQ(errorOf(" fndef (float a) -> float { return a; }" + vssrc + fssrc), "shader has invalid 'fndef' block");
        EXPECT_EQ(errorOf(fssrc + vssrc), "'vssrc' block must be defined before 'fssrc'\n");
        EXPECT_EQ(errorOf(vssrc + " fssrc [tex2d tex3d] { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }"), invalidTextures);
        EXPECT_EQ(errorOf(vssrc + " fssrc [tex2d tex2d tex2d tex2d tex2d tex2d tex2d tex2d tex2d] { output_color[0] = float4(1.0, 1.0, 1.0, 1.0); }"), invalidTextures);
        EXPECT_EQ(errorOf(" unknown {}" + vssrc + fssrc), unexpected);
        EXPECT_EQ(errorOf(vssrc + vssrc + fssrc), unexpected);
        EXPECT_EQ(errorOf(vssrc + " fssrc output_color[0] = float4(1.0, 1.0, 1.0, 1.0);"), unexpected);
        EXPECT_EQ(errorOf(vssrc), missingBlocks);
        EXPECT_EQ(errorOf(""), missingBlocks);
        EXPECT_EQ(errorOf(" const { color : float3 }" + vssrc + fssrc), illFormedConst);
        EXPECT_EQ(errorOf(" const { index : int2 }" + vssrc + fssrc), illFormedConst);
        EXPECT_EQ(errorOf(" const { transform : matrix3 }" + vssrc + fssrc), illFormedConst);
        EXPECT_EQ(errorOf(" const {}" + vssrc + fssrc), illFormedConst);
        return true;
    }
}

namespace test {
    void registerShaderTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(shader_bad_args_test);
        REGISTER_UNIT_TEST(shader_single_vertex_attribute_test);
        REGISTER_UNIT_TEST(shader_several_vertex_attributes_test);
        REGISTER_UNIT_TEST(shader_ids_accessibility_test);
        REGISTER_UNIT_TEST(shader_variable_types_test);
        REGISTER_UNIT_TEST(shader_fixed_block_test);
        REGISTER_UNIT_TEST(shader_fixed_matrix_types_test);
        REGISTER_UNIT_TEST(shader_fixed_integer_types_test);
        REGISTER_UNIT_TEST(shader_fixed_array_count_mismatch_test);
        REGISTER_UNIT_TEST(shader_const_block_test);
        REGISTER_UNIT_TEST(shader_const_block_length_test);
        REGISTER_UNIT_TEST(shader_const_block_arrays_test);
        REGISTER_UNIT_TEST(shader_ill_formed_source_result_test);
        REGISTER_UNIT_TEST(shader_inout_block_test);
        REGISTER_UNIT_TEST(shader_inout_block_remaining_types_test);
        REGISTER_UNIT_TEST(shader_inout_block_prohibited_types_test);
        REGISTER_UNIT_TEST(shader_fndef_block_test);
        REGISTER_UNIT_TEST(shader_builtin_functions_test);
        REGISTER_UNIT_TEST(shader_texture_types_test);
        REGISTER_UNIT_TEST(shader_frame_data_test);
        REGISTER_UNIT_TEST(shader_block_errors_test);
        REGISTER_UNIT_TEST(shader_multiple_output_colors_test);
        REGISTER_UNIT_TEST(shader_float_vertex_attribute_formats_test);
        REGISTER_UNIT_TEST(shader_integer_vertex_attribute_formats_test);
        REGISTER_UNIT_TEST(shader_header_blocks_reverse_order_test);
        REGISTER_UNIT_TEST(shader_header_blocks_repeated_and_empty_test);
        REGISTER_UNIT_TEST(shader_fndef_body_features_test);
        REGISTER_UNIT_TEST(shader_fndef_fragment_only_features_test);
        REGISTER_UNIT_TEST(shader_fndef_signature_types_test);
        REGISTER_UNIT_TEST(shader_prefixed_names_after_operators_test);
        REGISTER_UNIT_TEST(shader_error_messages_test);
        REGISTER_UNIT_TEST(shader_same_member_name_across_blocks_test);
    }
}
