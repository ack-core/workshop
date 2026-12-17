
#include "shader.h"
#include "util.h"
#include "rendering.h"

namespace {
    const std::string indent = "    ";
    const char *SEPARATORS = " ;,=-+*/{([\n\t\r";

    const std::size_t TYPES_COUNT = 14;
    const std::size_t TYPES_PASS_COUNT = 4;

    struct ShaderTypeInfo {
        const char* typeName;
        const char* nativeTypeName;
        std::size_t sizeInBytes;
    };

#if PLATFORM_IOS || PLATFORM_MAC
    const ShaderTypeInfo TYPE_SIZE_TABLE[TYPES_COUNT] = {
        // Passing from App side
        {"float4",  "float4",   16},
        {"int4",    "int4",     16},
        {"uint4",   "uint4",    16},
        {"matrix4", "float4x4", 64},
        // Internal shader types
        {"float1",  "float",    4},
        {"float2",  "float2",   8},
        {"float3",  "float3",   12},
        {"int1",    "int",      4},
        {"int2",    "int2",     8},
        {"int3",    "int3",     12},
        {"uint1",   "uint",     4},
        {"uint2",   "uint2",    8},
        {"uint3",   "uint3",    12},
        {"matrix3", "float3x3", 36},
    };
#endif
#ifdef PLATFORM_WASM
    const ShaderTypeInfo TYPE_SIZE_TABLE[TYPES_COUNT] = {
        // Passing from App side
        {"float4",  "vec4",   16},
        {"int4",    "ivec4",  16},
        {"uint4",   "uvec4",  16},
        {"matrix4", "mat4",   64},
        // Internal shader types
        {"float1",  "float",  4},
        {"float2",  "vec2",   8},
        {"float3",  "vec3",   12},
        {"int1",    "int",    4},
        {"int2",    "ivec2",  8},
        {"int3",    "ivec3",  12},
        {"uint1",   "uint",   4},
        {"uint2",   "uvec2",  8},
        {"uint3",   "uvec3",  12},
        {"matrix3", "mat3",   36},
    };
#endif
#ifdef PLATFORM_WINDOWS
    const ShaderTypeInfo TYPE_SIZE_TABLE[TYPES_COUNT] = {
        // Passing from App side
        {"float4",  "float4",   16},
        {"int4",    "int4",     16},
        {"uint4",   "uint4",    16},
        {"matrix4", "float4x4", 64},
        // Internal shader types
        {"float1",  "float",    4},
        {"float2",  "float2",   8},
        {"float3",  "float3",   12},
        {"int1",    "int",      4},
        {"int2",    "int2",     8},
        {"int3",    "int3",     12},
        {"uint1",   "uint",     4},
        {"uint2",   "uint2",    8},
        {"uint3",   "uint3",    12},
        {"matrix3", "float3x3", 36},
    };
#endif
}

namespace {
    struct NativeVertexFormat {
        const char *shaderTypeName;
        const char *nativeTypeName;
        std::uint32_t size;
        std::uint32_t components;
    };

#if PLATFORM_IOS || PLATFORM_MAC
    const NativeVertexFormat VTX_CONVERSION_TABLE[] = { // index is InputAttributeFormat value
        {"float2",  "packed_half2",          4, 2},
        {"float4",  "packed_half4",          8, 4},
        {"float",   "float",                 4, 1},
        {"float2",  "packed_float2",         8, 2},
        {"float3",  "packed_float3",        12, 3},
        {"float4",  "packed_float4",        16, 4},
        {"short2",  "packed_short2",         4, 2},
        {"short4",  "packed_short4",         8, 4},
        {"ushort2", "packed_ushort2",        4, 2},
        {"ushort4", "packed_ushort4",        8, 4},
        {"float2",  "rg16snorm<float2>",     4, 2},
        {"float4",  "rgba16snorm<float4>",   8, 4},
        {"float2",  "rg16unorm<float2>",     4, 2},
        {"float4",  "rgba16unorm<float4>",   8, 4},
        {"uchar4",  "packed_uchar4",         4, 4},
        {"float4",  "rgba8unorm<float4>",    4, 4},
        {"int",     "int",                   4, 1},
        {"int2",    "packed_int2",           8, 2},
        {"int3",    "packed_int3",          12, 3},
        {"int4",    "packed_int4",          16, 4},
        {"uint",    "uint",                  4, 1},
        {"uint2",   "packed_uint2",          8, 2},
        {"uint3",   "packed_uint3",         12, 3},
        {"uint4",   "packed_uint4",         16, 4}
    };
#endif
#ifdef PLATFORM_WASM
    const NativeVertexFormat VTX_CONVERSION_TABLE[] = { // index is InputAttributeFormat value
        {"float2",  "vec2",  4,  2},
        {"float4",  "vec4",  8,  4},
        {"float",   "float", 4,  1},
        {"float2",  "vec2",  8,  2},
        {"float3",  "vec3",  12, 3},
        {"float4",  "vec4",  16, 4},
        {"short2",  "ivec2", 4,  2},
        {"short4",  "ivec4", 8,  4},
        {"ushort2", "uvec2", 4,  2},
        {"ushort4", "uvec4", 8,  4},
        {"float2",  "vec2",  4,  2},
        {"float4",  "vec4",  8,  4},
        {"float2",  "vec2",  4,  2},
        {"float4",  "vec4",  8,  4},
        {"uchar4",  "uvec4", 4,  4},
        {"float4",  "vec4",  4,  4},
        {"int",     "int",   4,  1},
        {"int2",    "ivec2", 8,  2},
        {"int3",    "ivec3", 12, 3},
        {"int4",    "ivec4", 16, 4},
        {"uint",    "uint",  4,  1},
        {"uint2",   "uvec2", 8,  2},
        {"uint3",   "uvec3", 12, 3},
        {"uint4",   "uvec4", 16, 4},
    };
#endif
#ifdef PLATFORM_WINDOWS
    const NativeVertexFormat VTX_CONVERSION_TABLE[] = { // index is InputAttributeFormat value
        {"float2",  "float2", 4,  2},
        {"float4",  "float4", 8,  4},
        {"float",   "float",  4,  1},
        {"float2",  "float2", 8,  2},
        {"float3",  "float3", 12, 3},
        {"float4",  "float4", 16, 4},
        {"int2",    "int2",   4,  2},
        {"int4",    "int4",   8,  4},
        {"uint2",   "uint2",  4,  2},
        {"uint4",   "uint4",  8,  4},
        {"float2",  "float2", 4,  2},
        {"float4",  "float4", 8,  4},
        {"float2",  "float2", 4,  2},
        {"float4",  "float4", 8,  4},
        {"uint4",   "uint4",  4,  4},
        {"float4",  "float4", 4,  4},
        {"int",     "int",    4,  1},
        {"int2",    "int2",   8,  2},
        {"int3",    "int3",   12, 3},
        {"int4",    "int4",   16, 4},
        {"uint",    "uint",   4,  1},
        {"uint2",   "uint2",  8,  2},
        {"uint3",   "uint3",  12, 3},
        {"uint4",   "uint4",  16, 4},
    };
#endif
}

namespace shaderUtils {
    int getArrayMultiply(const std::string &varname) {
        int  multiply = 1;
        auto braceStart = varname.find('[');
        auto braceEnd = varname.rfind(']');
        
        if (braceStart != std::string::npos && braceEnd != std::string::npos) {
            std::size_t len;
            std::int64_t value = util::strstream::atoi(varname.data() + braceStart + 1, len);
            multiply = std::max(int(value), multiply);
        }
        
        return multiply;
    }
    bool shaderGetTypeSize(const std::string &typeName, const ShaderTypeInfo *types, std::size_t typeCount, std::string &outNativeTypeName, std::size_t &outSize) {
        for (std::size_t i = 0; i < typeCount; i++) {
            if (types[i].typeName == typeName) {
                outNativeTypeName = types[i].nativeTypeName;
                outSize = types[i].sizeInBytes;
                return true;
            }
        }
        
        return false;
    };
    void replace(std::string &target, const std::string &bit, const std::string &replacement, const std::string &prevAllowed, const std::initializer_list<std::string> &exceptions = {}) {
        std::size_t start_pos = 0;
        while ((start_pos = target.find(bit, start_pos)) != std::string::npos) {
            bool skip = false;

            for (const std::string &exception : exceptions) {
                if (::memcmp(target.data() + start_pos, exception.data(), exception.length()) == 0) {
                    skip = true;
                }
            }
            if (skip == false) {
                if (prevAllowed.find(target.data()[start_pos - 1]) != std::string::npos) {
                    target.replace(start_pos, bit.length(), replacement);
                    start_pos += replacement.length();
                    continue;
                }
            }

            start_pos++;
        }
    }
    void replace(std::string &target, const std::string &bit, const std::string &replacement, const std::string &prevAllowed, const std::string &postAllowed) {
        std::size_t start_pos = 0;
        while ((start_pos = target.find(bit, start_pos)) != std::string::npos) {
            if (start_pos == 0 || prevAllowed.find(target.data()[start_pos - 1]) != std::string::npos) {
                if (postAllowed.find(target.data()[start_pos + bit.length()]) != std::string::npos) {
                    target.replace(start_pos, bit.length(), replacement);
                    start_pos += replacement.length();
                    continue;
                }
            }
            
            start_pos++;
        }
    }
    bool formCodeBlock(const std::string &indent, util::strstream &stream, std::string &output) {
        stream.skipws();
        int  braceCounter = 1;
        char prev = '\n', next;
        
        while (stream && (next = stream.getChar()) && (next != '}' || --braceCounter > 0)) {
            if (prev == '\n') {
                for (int i = 0; i < braceCounter; i++) {
                    output += indent;
                }
            }
            if (next == '{') braceCounter++;
            output += next;
            if (next == '\n')  stream.skipws();
            prev = next;
        }
        
        return braceCounter == 0;
    }
}

namespace foundation {
    std::uint32_t InputLayout::getStride() const {
        std::uint32_t stride = 0;
        for (const InputLayout::Attribute &item : attributes) {
            stride += VTX_CONVERSION_TABLE[int(item.format)].size;
        }
        return stride;
    }
    
    std::string makeLines(const std::string &src) {
        std::string result;
        std::string::const_iterator left = std::begin(src);
        std::string::const_iterator right;
        char line[] = "/* 0000 */  ";
        int counter = 1;

        while ((right = std::find(left, std::end(src), '\n')) != std::end(src)) {
            line[6] = '0' + counter % 10;
            line[5] = '0' + (counter / 10) % 10;
            line[4] = '0' + (counter / 100) % 10;
            line[3] = '0' + (counter / 1000) % 10;
            result += std::string(line) + std::string(left, ++right);
            left = right;
            counter++;
        }

        return result;
    }
}

namespace {
#if PLATFORM_IOS || PLATFORM_MAC
    static const std::uint32_t VS_INPUT_INSTANCE_COUNT = 3;

    void transformTypes(std::string &code) {
        shaderUtils::replace(code, "float1", "float", SEPARATORS, SEPARATORS);
        shaderUtils::replace(code, "int1", "int", SEPARATORS, SEPARATORS);
        shaderUtils::replace(code, "uint1", "uint", SEPARATORS, SEPARATORS);
    }
    std::string transformCode(const std::string &src) {
        std::string result = src;
        transformTypes(result);
        shaderUtils::replace(result, "output_", "output.", SEPARATORS);
        shaderUtils::replace(result, "const_", "constants.", SEPARATORS);
        shaderUtils::replace(result, "frame_", "framedata.", SEPARATORS);
        shaderUtils::replace(result, "input_", "input.", SEPARATORS);
        return result;
    }
    std::uint32_t formVarsBlock(util::strstream &stream, std::string &output, std::size_t allowedTypeCount) {
        std::string varname, arg;
        std::uint32_t totalLength = 0;
        
        while (stream >> varname && varname[0] != '}') {
            if (stream >> util::sequence(":") >> arg) {
                std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
                std::string nativeTypeName;
                
                if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, allowedTypeCount, nativeTypeName, elementSize)) {
                    output += indent + nativeTypeName + " " + varname + ";\n";
                    totalLength += elementSize * elementCount;
                    continue;
                }
            }
            
            return std::uint32_t(0);
        }
        
        return totalLength;
    }
    void formEmptyFixedBlock(std::string &output) {
        output = "\n";
    }
    void formEmptyConstBlock(std::string &output) {
        output = "struct _Constants {\n};\n\n";
    }
    // Metal stage structs can't hold matrices and arrays, so '_InOut' members are flattened into '_InOutStage'
    void formInoutStructs(const std::string &members, const std::string &fields, const std::string &toStage, const std::string &fromStage, std::string &outputVS, std::string &outputFS) {
        outputVS = "struct _InOut {\n    float4 position;\n    float pointSize;\n" + members + "};\n\n";
        outputVS += "struct _InOutStage {\n    float4 position [[position]];\n    float pointSize [[point_size]];\n" + fields + "};\n\n";
        outputVS += "_InOutStage _toStage(thread const _InOut &v) {\n    _InOutStage s;\n    s.position = v.position;\n    s.pointSize = v.pointSize;\n";
        outputVS += toStage + "    return s;\n}\n\n";
        outputVS += "_InOut _fromStage(thread const _InOutStage &s) {\n    _InOut v;\n    v.position = s.position;\n    v.pointSize = s.pointSize;\n";
        outputVS += fromStage + "    return v;\n}\n\n";
        outputFS.clear();
    }
    void formEmptyInoutBlock(std::string &outputVS, std::string &outputFS) {
        formInoutStructs({}, {}, {}, {}, outputVS, outputFS);
    }
    bool formFixedBlock(util::strstream &stream, std::string &output) {
        std::string varname, arg;
        
        while (stream >> varname && varname[0] != '}') {
            if (stream >> util::sequence(":") >> arg >> util::sequence("=")) {
                std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
                std::string nativeTypeName;
                
                if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, TYPES_COUNT, nativeTypeName, elementSize)) {
                    if (varname.find('[') == std::string::npos) {
                        output += "constant " + nativeTypeName + " fixed_" + varname + " = " + nativeTypeName + "(";

                        if (stream >> util::braced(output, '[', ']')) {
                            output += ");\n\n";
                            continue;
                        }
                        else return false;
                    }

                    output += "constant " + nativeTypeName + " fixed_" + varname + " = {\n";
                    for (std::size_t i = 0; i < elementCount; i++) {
                        output += indent + nativeTypeName + "(";

                        if (stream >> util::braced(output, '[', ']')) {
                            output += "),\n";
                        }
                        else return false;
                    }
                    
                    output += "};\n\n";
                    continue;
                }
            }
            
            return false;
        }
        
        return true;
    }
    std::uint32_t formConstBlock(util::strstream &stream, std::string &output) {
        std::uint32_t constBlockLength = 0;
        output = "struct _Constants {\n";
        
        if ((constBlockLength = formVarsBlock(stream, output, TYPES_PASS_COUNT)) == 0) {
            return 0;
        }
        
        output += "};\n\n";
        return constBlockLength;
    }
    bool formInoutBlock(util::strstream &stream, std::string &outputVS, std::string &outputFS) {
        std::string varname, arg, members, fields, toStage, fromStage;
        std::size_t fieldIndex = 0;

        while (stream >> varname && varname[0] != '}') {
            std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
            std::string nativeTypeName;

            if ((stream >> util::sequence(":") >> arg) && shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, TYPES_COUNT, nativeTypeName, elementSize)) {
                const bool isArray = varname.find('[') != std::string::npos;
                const bool isMatrix = nativeTypeName.find('x') != std::string::npos;
                const std::size_t columns = isMatrix ? std::size_t(nativeTypeName.back() - '0') : 1;
                const std::string fieldType = isMatrix ? nativeTypeName.substr(0, 6) : nativeTypeName;
                const std::string qualifier = nativeTypeName[0] == 'i' || nativeTypeName[0] == 'u' ? " [[flat]]" : "";
                members += indent + nativeTypeName + " " + varname + ";\n";

                for (std::size_t i = 0; i < elementCount; i++) {
                    for (std::size_t c = 0; c < columns; c++) {
                        const std::string access = varname.substr(0, varname.find('[')) + (isArray ? "[" + std::to_string(i) + "]" : "") + (isMatrix ? "[" + std::to_string(c) + "]" : "");
                        const std::string field = "_f" + std::to_string(fieldIndex++);
                        fields += indent + fieldType + " " + field + qualifier + ";\n";
                        toStage += indent + "s." + field + " = v." + access + ";\n";
                        fromStage += indent + "v." + access + " = s." + field + ";\n";
                    }
                }
                continue;
            }

            return false;
        }

        formInoutStructs(members, fields, toStage, fromStage, outputVS, outputFS);
        return fieldIndex > 0;
    }
    void addFNDefBlock(const std::string &r, const std::string &name, const std::string &sgn, const std::string &cb, std::string &functions, std::string &funcdefs) {
        functions += "    " + r + " " + name + "(" + sgn + ") {\n";
        functions += cb;
        functions += "    }\n\n";
        funcdefs += "#define " + name + " _fn." + name + "\n";
    }
    std::string formInput(const std::vector<foundation::InputLayout::Attribute> &desc, const char *prefix, const char *assign, std::string &output) {
        std::string variables;
        std::size_t index = 0;
        std::uint32_t offset = 0;
        offset = 0;
        
        for (const auto &item : desc) {
            const NativeVertexFormat &fmt = VTX_CONVERSION_TABLE[int(item.format)];
            variables += indent + "const " + fmt.shaderTypeName + " " + prefix + item.name + " = " + fmt.shaderTypeName + "(" + std::string(assign) + item.name + ");\n";
            output += indent + fmt.nativeTypeName + " " + item.name + ";\n";
            offset += fmt.size;
            index++;
        }
        
        return variables;
    }
    void formTextureSlots(const bool *textureCube, const std::string &extra, std::string &args, std::string &fn) {
        std::string types, textures, samplers;

        for (std::uint32_t i = 0; i < foundation::RenderingInterface::MAX_TEXTURES; i++) {
            const std::string index = std::to_string(i);
            const std::string type = textureCube[i] ? "texturecube<float>" : "texture2d<float>";
            args += indent + "sampler _sampler" + index + " [[sampler(" + index + ")]],\n";
            args += indent + type + " _texture" + index + " [[texture(" + index + ")]],\n";
            types += (i ? ", " : "") + type;
            textures += ", _texture" + index;
            samplers += ", _sampler" + index;
        }

        fn = indent + "_FN<" + types + "> _fn {framedata, constants" + textures + samplers + extra + "};\n";
    }
    void formVSBlock(const foundation::InputLayout &layout, const std::string &fixed, const std::string &consts, const std::string &inoutVS, const std::string &funcs, const std::string &cb, const std::string &fdefs, std::string &vsout) {
        vsout =
            "#include <metal_stdlib>\n"
            "using namespace metal;\n"
            "\n"
            "#define _sign(a) (2.0 * step(0.0, a) - 1.0)\n"
            "#define _sin(a) sin(a)\n"
            "#define _cos(a) cos(a)\n"
            "#define _abs(a) abs(a)\n"
            "#define _sat(a) saturate(a)\n"
            "#define _frac(a) fract(a)\n"
            "#define _transform(a, b) ((b) * (a))\n"
            "#define _dot(a, b) dot((a), (b))\n"
            "#define _cross(a, b) cross((a), (b))\n"
            "#define _len(a) length(a)\n"
            "#define _pow(a, b) pow((a), (b))\n"
            "#define _floor(a) floor(a)\n"
            "#define _clamp(a) clamp(a, 0.0, 1.0)\n"
            "#define _norm(a) normalize(a)\n"
            "#define _lerp(a, b, k) mix((a), (b), k)\n"
            "#define _select(a, b, k) select((a), (b), k)\n"
            "#define _step(k, a) step((k), (a))\n"
            "#define _smooth(a, b, k) smoothstep((a), (b), (k))\n"
            "#define _min(a, b) min((a), (b))\n"
            "#define _max(a, b) max((a), (b))\n"
            "#define _tex2d(i, a) _texture##i.sample(_sampler##i, a)\n"
            "#define _texcube(i, a) _texture##i.sample(_sampler##i, a)\n"
            "#define _discard() discard_fragment()\n"
            "#define _fragcoord() _fc\n"
            "\n"
            "struct _FrameData {\n"
            "    float4x4 plmVPMatrix;\n"
            "    float4x4 stdVPMatrix;\n"
            "    float4x4 invVPMatrix;\n"
            "    float4 cameraPosition;\n"
            "    float4 cameraDirection;\n"
            "    float4 rtBounds;\n"
            "};\n\n";

        vsout += fixed;
        vsout += consts;
        vsout += inoutVS;

        std::string templateArgs, textures, samplers;

        for (std::uint32_t i = 0; i < foundation::RenderingInterface::MAX_TEXTURES; i++) {
            const std::string index = std::to_string(i);
            templateArgs += std::string(i ? ", " : "") + "typename _T" + index;
            textures += indent + "thread const _T" + index + " &_texture" + index + ";\n";
            samplers += indent + "thread const sampler &_sampler" + index + ";\n";
        }

        vsout += "template<" + templateArgs + "> struct _FN {\n";
        vsout += indent + "constant const _FrameData &framedata;\n";
        vsout += indent + "constant const _Constants &constants;\n";
        vsout += textures + samplers;
        vsout += indent + "float4 _fc;\n\n";

        vsout += transformCode(funcs);
        vsout += "};\n";
        vsout += fdefs;
        
        vsout += "\nstruct _VSVertexIn {\n";
        std::string variables = formInput(layout.attributes, "vertex_", "vertices[vertex_ID].", vsout);
        vsout += "};\n\nvertex _InOutStage main_vertex(\n";
        
        if (layout.repeat > 1) {
            vsout += "    unsigned int _r_ID [[vertex_id]],\n    unsigned int _i_ID [[instance_id]],\n";
        }
        else {
            vsout += "    unsigned int _v_ID [[vertex_id]],\n    unsigned int _i_ID [[instance_id]],\n";
        }

        const bool textureCube[foundation::RenderingInterface::MAX_TEXTURES] = {};
        std::string textureArgs, textureFn;
        formTextureSlots(textureCube, "", textureArgs, textureFn);

        vsout += textureArgs;
        vsout +=
            "    constant _FrameData &framedata [[buffer(0)]],\n"
            "    constant _Constants &constants [[buffer(1)]],\n"
            "    device const _VSVertexIn *vertices [[buffer(2)]],\n"
            "    constant uint &_instanceCount [[buffer(";

        vsout += std::to_string(VS_INPUT_INSTANCE_COUNT);
        vsout += ")]])\n{\n";

        if (layout.repeat > 1) {
            vsout += "    const int repeat_ID = _r_ID;\n";
            vsout += "    const int vertex_ID = _i_ID / _instanceCount;\n";
            vsout += "    const int instance_ID = _i_ID % _instanceCount;\n";
        }
        else {
            vsout += "    const int repeat_ID = 0;\n";
            vsout += "    const int vertex_ID = _v_ID;\n";
            vsout += "    const int instance_ID = _i_ID;\n";
        }
        
        vsout += variables;
        vsout += textureFn;
        vsout += "    _InOut output;\n    output.pointSize = 1.0;\n\n";
        vsout += transformCode(cb);
        vsout += "\n    (void)repeat_ID; (void)vertex_ID; (void)instance_ID;(void)_fn;\n";
        vsout += "    return _toStage(output);\n}\n\n";
    }
    void formFSBlock(const std::string &fixed, const std::string &consts, const std::string &inoutFS, const std::string &funcs, const std::string &cb, const std::string &fdefs, const bool *textureCube, std::string &fsout) {
        std::string textureArgs, textureFn;
        formTextureSlots(textureCube, ", _fc", textureArgs, textureFn);

        fsout +=
            "struct _Output {\n"
            "    float4 c0[[color(0)]];\n"
            "    float4 c1[[color(1)]];\n"
            "    float4 c2[[color(2)]];\n"
            "    float4 c3[[color(3)]];\n"
            "};\n\n"
            "fragment _Output main_fragment(\n"
            "    _InOutStage _stage [[stage_in]],\n";

        fsout += textureArgs;
        fsout += "    constant _FrameData &framedata [[buffer(0)]],\n";
        fsout += "    constant _Constants &constants [[buffer(1)]])\n{\n";
        fsout += "    const _InOut input = _fromStage(_stage);\n";
        fsout += "    const float4 _fc = float4(input.position.xy / framedata.rtBounds.xy, input.position.zw);\n";
        fsout += "    float4 output_color[4] = {};\n" + textureFn + "\n";
        
        std::string codeBlock = cb;
        transformTypes(codeBlock);
        shaderUtils::replace(codeBlock, "const_", "constants.", SEPARATORS);
        shaderUtils::replace(codeBlock, "frame_", "framedata.", SEPARATORS);
        shaderUtils::replace(codeBlock, "input_", "input.", SEPARATORS);
        fsout += codeBlock;
        
        fsout += "\n    return _Output {output_color[0], output_color[1], output_color[2], output_color[3]};\n";
        fsout += "    (void)_fc;(void)_fn;\n";
        fsout += "}\n";
    }
#endif
#ifdef PLATFORM_WASM
static const std::string SHADER_DEFINES =
    "#version 300 es\n"
    "\n"
    "#define _sign(a) (2.0 * step(0.0, a) - 1.0)\n"
    "#define _sin(a) sin(a)\n"
    "#define _cos(a) cos(a)\n"
    "#define _abs(a) abs(a)\n"
    "#define _sat(a) clamp(a, 0.0, 1.0)\n"
    "#define _frac(a) fract(a)\n"
    "#define _transform(a, b) ((b) * (a))\n"
    "#define _dot(a, b) dot((a), (b))\n"
    "#define _cross(a, b) cross((a), (b))\n"
    "#define _len(a) length(a)\n"
    "#define _pow(a, b) pow((a), (b))\n"
    "#define _floor(a) floor(a)\n"
    "#define _clamp(a) clamp(a, 0.0, 1.0)\n"
    "#define _norm(a) normalize(a)\n"
    "#define _lerp(a, b, k) mix((a), (b), k)\n"
    "#define _select(a, b, k) (k ? (b) : (a))\n"
    "#define _step(k, a) step((k), (a))\n"
    "#define _smooth(a, b, k) smoothstep((a), (b), (k))\n"
    "#define _min(a, b) min((a), (b))\n"
    "#define _max(a, b) max((a), (b))\n"
    "#define _fragcoord() _fc\n"
    "\n"
    "precision mediump float;\n"
    "\n"
    "layout(std140) uniform _FrameData {\n"
    "    mediump mat4 plmVPMatrix;\n"
    "    mediump mat4 stdVPMatrix;\n"
    "    mediump mat4 invVPMatrix;\n"
    "    mediump vec4 cameraPosition;\n"
    "    mediump vec4 cameraDirection;\n"
    "    mediump vec4 rtBounds;\n"
    "}\n"
    "framedata;\n\n"
    "vec4 _fc;\n\n";

std::string transformCode(const std::string &src) {
    std::string result = src;
    shaderUtils::replace(result, "float", "vec", SEPARATORS, "234");
    shaderUtils::replace(result, "int", "ivec", SEPARATORS, "234");
    shaderUtils::replace(result, "uint", "uvec", SEPARATORS, "234");
    shaderUtils::replace(result, "float1", "float", SEPARATORS, SEPARATORS);
    shaderUtils::replace(result, "int1", "int", SEPARATORS, SEPARATORS);
    shaderUtils::replace(result, "uint1", "uint", SEPARATORS, SEPARATORS);
    shaderUtils::replace(result, "const_", "constants.", SEPARATORS);
    shaderUtils::replace(result, "frame_", "framedata.", SEPARATORS);
    return result;
}
std::uint32_t formVarsBlock(util::strstream &stream, std::string &output, std::size_t allowedTypeCount, std::string *varyingsFS = nullptr) {
    std::string varname, arg;
    std::uint32_t totalLength = 0;

    while (stream >> varname && varname[0] != '}') {
        if (stream >> util::sequence(":") >> arg) {
            std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
            std::string nativeTypeName;

            if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, allowedTypeCount, nativeTypeName, elementSize)) {
                if (varyingsFS) {
                    // integer varyings must be flat
                    const std::string flat = nativeTypeName[0] == 'i' || nativeTypeName[0] == 'u' ? "flat " : "";
                    const std::string decl = "mediump " + nativeTypeName + " passing_" + varname + ";\n";
                    output += flat + "out " + decl;
                    *varyingsFS += flat + "in " + decl;
                }
                else {
                    output += indent + "mediump " + nativeTypeName + " " + varname + ";\n";
                }
                totalLength += elementSize * elementCount;
                continue;
            }
        }

        return std::uint32_t(0);
    }

    return totalLength;
}
void formEmptyFixedBlock(std::string &output) {
    output = "\n";
}
void formEmptyConstBlock(std::string &output) {
    output = "\n";
}
void formEmptyInoutBlock(std::string &outputVS, std::string &outputFS) {
    outputVS = "\n";
    outputFS = "\n";
}
bool formFixedBlock(util::strstream &stream, std::string &output) {
    std::string varname, arg;
    
    while (stream >> varname && varname[0] != '}') {
        if (stream >> util::sequence(":") >> arg >> util::sequence("=")) {
            std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
            std::string nativeTypeName;
            
            if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, TYPES_COUNT, nativeTypeName, elementSize)) {
                if (varname.find('[') == std::string::npos) {
                    output += "const mediump " + nativeTypeName + " fixed_" + varname + " = " + nativeTypeName + "(";

                    if (stream >> util::braced(output, '[', ']')) {
                        output += ");\n\n";
                        continue;
                    }
                    else return false;
                }

                output += "const mediump " + nativeTypeName + " fixed_" + varname + " = " + nativeTypeName + "[](\n";
                for (std::size_t i = 0; i < elementCount; i++) {
                    output += indent + nativeTypeName + "(";

                    if (stream >> util::braced(output, '[', ']')) {
                        output += i == elementCount -1 ? ")\n" : "),\n";
                    }
                    else return false;
                }

                output += ");\n\n";
                continue;
            }
        }
        
        return false;
    }
    
    return true;
}
std::uint32_t formConstBlock(util::strstream &stream, std::string &output) {
    std::uint32_t constBlockLength = 0;
    output = "layout(std140) uniform _Constants {\n";
    
    if ((constBlockLength = formVarsBlock(stream, output, TYPES_PASS_COUNT)) == 0) {
        return 0;
    }
    
    output += "}\nconstants;\n\n";
    return constBlockLength;
}
bool formInoutBlock(util::strstream &stream, std::string &outputVS, std::string &outputFS) {
    outputVS.clear();
    outputFS.clear();

    if (formVarsBlock(stream, outputVS, TYPES_COUNT, &outputFS) == 0) {
        return false;
    }

    outputVS += "\n";
    outputFS += "\n";
    return true;
}
void addFNDefBlock(const std::string &r, const std::string &name, const std::string &sgn, const std::string &cb, std::string &functions, std::string &funcdefs) {
    functions += r + " " + name + "(" + sgn + ") {\n";
    functions += cb;
    functions += "}\n\n";
    funcdefs.clear();
}
void formVSBlock(const foundation::InputLayout &layout, const std::string &fixed, const std::string &consts, const std::string &inoutVS, const std::string &funcs, const std::string &cb, const std::string &fdefs, std::string &vsout) {
    vsout = SHADER_DEFINES;
    vsout += "#define _tex2d(i, a) texture(_samplers[i], a)\n";
    vsout += "#define _texcube(i, a) vec4(0.0)\n";
    vsout += "#define _discard()\n";
    vsout += "#define output_position gl_Position\n\n";
    vsout += "uniform sampler2D _samplers[" + std::to_string(foundation::RenderingInterface::MAX_TEXTURES) + "];\n\n";
    vsout += fixed;
    vsout += consts;
    vsout += transformCode(funcs);
    vsout += inoutVS;
    
    for (std::size_t i = 0; i < layout.attributes.size(); i++) {
        const foundation::InputLayout::Attribute &attribute = layout.attributes[i];
        const std::string type = std::string(VTX_CONVERSION_TABLE[int(attribute.format)].nativeTypeName);
        vsout += "layout(location = " + std::to_string(i) + ") in " + type + " vertex_" + std::string(attribute.name) + ";\n";
    }
    if (layout.attributes.size()) {
        vsout += "\n";
    }
    
    if (layout.repeat > 1) {
        vsout += "uniform int _instance_count;\n";
        vsout += "\n#define repeat_ID gl_VertexID\n";
        vsout += "\nvoid main() {\n    int vertex_ID = gl_InstanceID / _instance_count;\n    int instance_ID = gl_InstanceID % _instance_count;\n";
    }
    else {
        vsout += "\n#define repeat_ID 0\n#define vertex_ID gl_VertexID\n#define instance_ID gl_InstanceID\n";
        vsout += "\nvoid main() {\n";
    }
    
    std::string codeBlock = transformCode(cb);
    shaderUtils::replace(codeBlock, "output_", "passing_", SEPARATORS, {"output_position"});
    vsout += codeBlock;
    
    vsout += "    gl_Position.y *= -1.0;\n";
    vsout += "}\n\n";    
}
void formFSBlock(const std::string &fixed, const std::string &consts, const std::string &inoutFS, const std::string &funcs, const std::string &cb, const std::string &fdefs, const bool *textureCube, std::string &fsout) {
    std::string tex2d = "vec4 _tex2d(int i, vec2 a) {\n";
    std::string texcube = "vec4 _texcube(int i, vec3 a) {\n";
    fsout = SHADER_DEFINES;
    fsout += "#define _discard() discard\n";

    for (std::uint32_t i = 0; i < foundation::RenderingInterface::MAX_TEXTURES; i++) {
        const std::string index = std::to_string(i);
        fsout += std::string("uniform ") + (textureCube[i] ? "samplerCube" : "sampler2D") + " _sampler" + index + ";\n";
        (textureCube[i] ? texcube : tex2d) += indent + "if (i == " + index + ") return texture(_sampler" + index + ", a);\n";
    }

    fsout += "\n" + tex2d + indent + "return vec4(0.0);\n}\n\n" + texcube + indent + "return vec4(0.0);\n}\n\n";
    fsout += fixed + consts;
    fsout += transformCode(funcs);
    fsout += inoutFS;
    std::string codeBlock = transformCode(cb);
    shaderUtils::replace(codeBlock, "input_", "passing_", SEPARATORS, {"input_position"});
    
    fsout += "out vec4 output_color[4];\n\n";
    fsout += "void main() {\n";
    fsout += "    _fc = vec4(gl_FragCoord.xy / framedata.rtBounds.xy, gl_FragCoord.zw);\n";
    fsout += codeBlock;
    fsout += "}\n\n";
}

#endif
#ifdef PLATFORM_WINDOWS
static const std::string SHADER_DEFINES =
    "#define _sign(a) (2.0 * step(0.0, a) - 1.0)\n"
    "#define _sin(a) sin(a)\n"
    "#define _cos(a) cos(a)\n"
    "#define _abs(a) abs(a)\n"
    "#define _sat(a) saturate(a)\n"
    "#define _frac(a) frac(a)\n"
    "#define _transform(a, b) mul((b), (a))\n"
    "#define _dot(a, b) dot((a), (b))\n"
    "#define _cross(a, b) cross((a), (b))\n"
    "#define _len(a) length(a)\n"
    "#define _pow(a, b) pow((a), (b))\n"
    "#define _floor(a) floor(a)\n"
    "#define _clamp(a) saturate(a)\n"
    "#define _norm(a) normalize(a)\n"
    "#define _lerp(a, b, k) lerp((a), (b), k)\n"
    "#define _select(a, b, k) ((k) ? (b) : (a))\n"
    "#define _step(k, a) step((k), (a))\n"
    "#define _smooth(a, b, k) smoothstep((a), (b), (k))\n"
    "#define _min(a, b) min((a), (b))\n"
    "#define _max(a, b) max((a), (b))\n"
    "\n"
    "cbuffer _FrameData : register(b0) {\n"
    "    float4x4 frame_plmVPMatrix;\n"
    "    float4x4 frame_stdVPMatrix;\n"
    "    float4x4 frame_invVPMatrix;\n"
    "    float4 frame_cameraPosition;\n"
    "    float4 frame_cameraDirection;\n"
    "    float4 frame_rtBounds;\n"
    "};\n\n"
    "static float4 _fc;\n\n";

std::string transformCode(const std::string &src) {
    std::string result = src;
    // fxc doesn't support macros with empty parameter list
    shaderUtils::replace(result, "_discard()", "discard", SEPARATORS);
    shaderUtils::replace(result, "_fragcoord()", "_fc", SEPARATORS);
    shaderUtils::replace(result, "output_", "output.", SEPARATORS);
    shaderUtils::replace(result, "input_", "input.", SEPARATORS);
    shaderUtils::replace(result, "float1", "float", SEPARATORS, SEPARATORS);
    shaderUtils::replace(result, "int1", "int", SEPARATORS, SEPARATORS);
    shaderUtils::replace(result, "uint1", "uint", SEPARATORS, SEPARATORS);
    return result;
}
std::string formTextureSlots(const bool *textureCube) {
    std::string result;

    for (std::uint32_t i = 0; i < foundation::RenderingInterface::MAX_TEXTURES; i++) {
        const std::string index = std::to_string(i);
        result += std::string(textureCube[i] ? "TextureCube" : "Texture2D") + " _texture" + index + " : register(t" + index + ");\n";
        result += "SamplerState _sampler" + index + " : register(s" + index + ");\n";
    }

    return result + "\n";
}
// withSemantics == true: 'inout' struct members with interpolation semantics
std::uint32_t formVarsBlock(util::strstream &stream, std::string &output, std::size_t allowedTypeCount, const std::string &prefix, bool withSemantics) {
    std::string varname, arg;
    std::uint32_t totalLength = 0;
    std::uint32_t semanticIndex = 0;

    while (stream >> varname && varname[0] != '}') {
        if (stream >> util::sequence(":") >> arg) {
            std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
            std::string nativeTypeName;

            if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, allowedTypeCount, nativeTypeName, elementSize)) {
                if (withSemantics) {
                    // integer values can't be interpolated
                    const std::string qualifier = nativeTypeName[0] == 'i' || nativeTypeName[0] == 'u' ? "nointerpolation " : "";
                    output += indent + qualifier + nativeTypeName + " " + prefix + varname + " : TEXCOORD" + std::to_string(semanticIndex) + ";\n";
                    semanticIndex += std::uint32_t((elementSize + 15) / 16 * elementCount);
                }
                else {
                    output += indent + nativeTypeName + " " + prefix + varname + ";\n";
                }
                totalLength += std::uint32_t(elementSize * elementCount);
                continue;
            }
        }

        return std::uint32_t(0);
    }

    return totalLength;
}
void formEmptyFixedBlock(std::string &output) {
    output = "\n";
}
void formEmptyConstBlock(std::string &output) {
    output = "\n";
}
void formEmptyInoutBlock(std::string &outputVS, std::string &outputFS) {
    outputVS = "struct _InOut {\n    float4 position : SV_Position;\n};\n\n";
    outputFS = outputVS;
}
bool formFixedBlock(util::strstream &stream, std::string &output) {
    std::string varname, arg;

    while (stream >> varname && varname[0] != '}') {
        if (stream >> util::sequence(":") >> arg >> util::sequence("=")) {
            std::size_t elementSize = 0, elementCount = shaderUtils::getArrayMultiply(varname);
            std::string nativeTypeName;

            if (shaderUtils::shaderGetTypeSize(arg, TYPE_SIZE_TABLE, TYPES_COUNT, nativeTypeName, elementSize)) {
                if (varname.find('[') == std::string::npos) {
                    output += "static const " + nativeTypeName + " fixed_" + varname + " = " + nativeTypeName + "(";

                    if (stream >> util::braced(output, '[', ']')) {
                        output += ");\n\n";
                        continue;
                    }
                    else return false;
                }

                output += "static const " + nativeTypeName + " fixed_" + varname + " = {\n";
                for (std::size_t i = 0; i < elementCount; i++) {
                    output += indent + nativeTypeName + "(";

                    if (stream >> util::braced(output, '[', ']')) {
                        output += "),\n";
                    }
                    else return false;
                }

                output += "};\n\n";
                continue;
            }
        }

        return false;
    }

    return true;
}
std::uint32_t formConstBlock(util::strstream &stream, std::string &output) {
    std::uint32_t constBlockLength = 0;
    output = "cbuffer _Constants : register(b1) {\n";

    if ((constBlockLength = formVarsBlock(stream, output, TYPES_PASS_COUNT, "const_", false)) == 0) {
        return 0;
    }

    output += "};\n\n";
    return constBlockLength;
}
bool formInoutBlock(util::strstream &stream, std::string &outputVS, std::string &outputFS) {
    outputVS = "struct _InOut {\n    float4 position : SV_Position;\n";

    if (formVarsBlock(stream, outputVS, TYPES_COUNT, "", true) == 0) {
        return false;
    }

    outputVS += "};\n\n";
    outputFS = outputVS;
    return true;
}
void addFNDefBlock(const std::string &r, const std::string &name, const std::string &sgn, const std::string &cb, std::string &functions, std::string &funcdefs) {
    functions += r + " " + name + "(" + sgn + ") {\n";
    functions += cb;
    functions += "}\n\n";
    funcdefs.clear();
}
void formVSBlock(const foundation::InputLayout &layout, const std::string &fixed, const std::string &consts, const std::string &inoutVS, const std::string &funcs, const std::string &cb, const std::string &fdefs, std::string &vsout) {
    vsout = SHADER_DEFINES;
    vsout += "#define _tex2d(i, a) _texture##i.SampleLevel(_sampler##i, a, 0)\n";
    vsout += "#define _texcube(i, a) float4(0.0, 0.0, 0.0, 0.0)\n\n";
    const bool textureCube[foundation::RenderingInterface::MAX_TEXTURES] = {};
    vsout += formTextureSlots(textureCube);
    vsout += fixed;
    vsout += consts;
    vsout += inoutVS;

    if (layout.repeat > 1) {
        vsout += "cbuffer _DrawData : register(b2) {\n    uint _instanceCount;\n};\n\n";
    }

    std::string variables;

    if (layout.attributes.size()) {
        vsout += "struct _VSIn {\n";

        for (std::size_t i = 0; i < layout.attributes.size(); i++) {
            const foundation::InputLayout::Attribute &attribute = layout.attributes[i];
            const NativeVertexFormat &fmt = VTX_CONVERSION_TABLE[int(attribute.format)];
            vsout += indent + fmt.nativeTypeName + " " + attribute.name + " : VTX" + std::to_string(i) + ";\n";
            variables += indent + "const " + fmt.shaderTypeName + " vertex_" + attribute.name + " = _vertex." + attribute.name + ";\n";
        }

        vsout += "};\n\n";
    }

    vsout += transformCode(funcs);
    vsout += "_InOut main(\n";

    if (layout.attributes.size()) {
        vsout += "    _VSIn _vertex,\n";
    }

    vsout += "    uint _v_ID : SV_VertexID,\n    uint _i_ID : SV_InstanceID)\n{\n";

    if (layout.repeat > 1) {
        vsout += "    const int repeat_ID = _v_ID;\n";
        vsout += "    const int vertex_ID = _i_ID / _instanceCount;\n";
        vsout += "    const int instance_ID = _i_ID % _instanceCount;\n";
    }
    else {
        vsout += "    const int repeat_ID = 0;\n";
        vsout += "    const int vertex_ID = _v_ID;\n";
        vsout += "    const int instance_ID = _i_ID;\n";
    }

    vsout += variables;
    vsout += "    _InOut output = (_InOut)0;\n\n";
    vsout += transformCode(cb);
    vsout += "\n    return output;\n}\n\n";
}
void formFSBlock(const std::string &fixed, const std::string &consts, const std::string &inoutFS, const std::string &funcs, const std::string &cb, const std::string &fdefs, const bool *textureCube, std::string &fsout) {
    fsout = SHADER_DEFINES;
    fsout += "#define _tex2d(i, a) _texture##i.Sample(_sampler##i, a)\n";
    fsout += "#define _texcube(i, a) _texture##i.Sample(_sampler##i, a)\n\n";
    fsout += formTextureSlots(textureCube);
    fsout += fixed;
    fsout += consts;
    fsout += inoutFS;
    fsout += transformCode(funcs);
    int outputCount = 1;
    for (int i = 1; i < 4; i++) {
        if (cb.find("output_color[" + std::to_string(i) + "]") != std::string::npos) {
            outputCount = i + 1;
        }
    }

    std::string outputFields, outputValues;
    for (int i = 0; i < outputCount; i++) {
        outputFields += "    float4 c" + std::to_string(i) + " : SV_Target" + std::to_string(i) + ";\n";
        outputValues += std::string(i ? ", " : "") + "output_color[" + std::to_string(i) + "]";
    }

    fsout += "struct _Output {\n" + outputFields + "};\n\n";
    fsout +=
        "_Output main(_InOut input) {\n"
        "    _fc = float4(input.position.xy / frame_rtBounds.xy, input.position.z, 1.0 / input.position.w);\n"
        "    float4 output_color[4] = {(float4)0, (float4)0, (float4)0, (float4)0};\n\n";

    std::string codeBlock = cb;
    shaderUtils::replace(codeBlock, "_discard()", "discard", SEPARATORS);
    shaderUtils::replace(codeBlock, "_fragcoord()", "_fc", SEPARATORS);
    shaderUtils::replace(codeBlock, "input_", "input.", SEPARATORS);
    shaderUtils::replace(codeBlock, "float1", "float", SEPARATORS, SEPARATORS);
    shaderUtils::replace(codeBlock, "int1", "int", SEPARATORS, SEPARATORS);
    shaderUtils::replace(codeBlock, "uint1", "uint", SEPARATORS, SEPARATORS);
    fsout += codeBlock;

    fsout += "\n    _Output _out = {" + outputValues + "};\n";
    fsout += "    return _out;\n}\n\n";
}

#endif
}

namespace foundation {
    std::tuple<std::string, std::string, std::uint32_t> makePlatformShaderSource(const char *src, const InputLayout &layout, std::string &error) {
        util::strstream input = util::strstream(src, strlen(src));
        
        bool completed = true;
        bool fixedBlockDone = false;
        bool constBlockDone = false;
        bool inoutBlockDone = false;
        bool vssrcBlockDone = false;
        bool fssrcBlockDone = false;
        
        std::string blockName;
        std::uint32_t constBlockLength = 0;
        
        std::string shaderBlockFixed;
        std::string shaderBlockConsts;
        std::string shaderBlockInoutVS;
        std::string shaderBlockInoutFS;
        std::string shaderBlockFunctions;
        std::string shaderBlockFuncdefs;
        
        std::string resultvs, resultfs;
        error.clear();
        
        if (!layout.attributes.empty() || layout.repeat >= 1) {
            while (input >> blockName) {
                if (fixedBlockDone == false && blockName == "fixed" && (input >> util::sequence("{"))) {
                    if (formFixedBlock(input, shaderBlockFixed) == false) {
                        error = "shader has ill-formed 'fixed' block";
                        completed = false;
                        break;
                    }

                    fixedBlockDone = true;
                    continue;
                }
                if (constBlockDone == false && blockName == "const" && (input >> util::sequence("{"))) {
                    if ((constBlockLength = formConstBlock(input, shaderBlockConsts)) == 0) {
                        error = "shader has ill-formed 'const' block";
                        completed = false;
                        break;
                    }
                    constBlockDone = true;
                    continue;
                }
                if (inoutBlockDone == false && blockName == "inout" && (input >> util::sequence("{"))) {
                    if (formInoutBlock(input, shaderBlockInoutVS, shaderBlockInoutFS) == false) {
                        error = "shader has ill-formed 'inout' block";
                        completed = false;
                        break;
                    }
                    inoutBlockDone = true;
                    continue;
                }
                if (blockName == "fndef") {
                    std::string funcName;
                    std::string funcSignature;
                    std::string funcReturnType;

                    if (input >> util::word(funcName) >> util::braced(funcSignature, '(', ')') >> util::sequence("->") >> funcReturnType >> util::sequence("{")) {
                        std::string codeBlock;

                        if (shaderUtils::formCodeBlock("        ", input, codeBlock)) {
                            addFNDefBlock(funcReturnType, funcName, funcSignature, codeBlock, shaderBlockFunctions, shaderBlockFuncdefs);
                        }
                        else {
                            error = "shader has uncompleted 'fndef' block";
                            completed = false;
                            break;
                        }
                    }
                    else {
                        error = "shader has invalid 'fndef' block";
                        completed = false;
                        break;
                    }
                    continue;
                }
                if (vssrcBlockDone == false && blockName == "vssrc" && (input >> util::sequence("{"))) {
                    if (fixedBlockDone == false) {
                        fixedBlockDone = true;
                        formEmptyFixedBlock(shaderBlockFixed);
                    }
                    if (constBlockDone == false) {
                        constBlockDone = true;
                        formEmptyConstBlock(shaderBlockConsts);
                    }
                    if (inoutBlockDone == false) {
                        inoutBlockDone = true;
                        formEmptyInoutBlock(shaderBlockInoutVS, shaderBlockInoutFS);
                    }

                    std::string codeBlock;
                    if (shaderUtils::formCodeBlock(indent, input, codeBlock) == false) {
                        error = "shader has uncompleted 'vssrc' block";
                        completed = false;
                        break;
                    }

                    formVSBlock(layout, shaderBlockFixed, shaderBlockConsts, shaderBlockInoutVS, shaderBlockFunctions, codeBlock, shaderBlockFuncdefs, resultvs);
                    vssrcBlockDone = true;
                    continue;
                }
                if (fssrcBlockDone == false && blockName == "fssrc") {
                    std::string typesList;
                    input.skipws();

                    if (input.peekChar() == '[') {
                        input >> util::braced(typesList, '[', ']');
                    }
                    if ((input >> util::sequence("{")) == false) {
                        error = "shader has unexpected block\n";
                        break;
                    }
                    if (vssrcBlockDone == false) {
                        error = "'vssrc' block must be defined before 'fssrc'\n";
                        completed = false;
                        break;
                    }

                    util::strstream typesInput(typesList.data(), typesList.length());
                    std::string typeName;
                    bool textureCube[foundation::RenderingInterface::MAX_TEXTURES] = {};
                    std::uint32_t typeCount = 0;

                    while (error.empty() && typesInput >> typeName) {
                        if (typeCount < foundation::RenderingInterface::MAX_TEXTURES && (typeName == "tex2d" || typeName == "cube")) {
                            textureCube[typeCount++] = typeName == "cube";
                        }
                        else {
                            error = "shader has invalid texture types in 'fssrc' block";
                        }
                    }
                    if (error.empty() == false) {
                        completed = false;
                        break;
                    }

                    std::string codeBlock;
                    if (shaderUtils::formCodeBlock(indent, input, codeBlock) == false) {
                        error = "shader has uncompleted 'fssrc' block";
                        completed = false;
                        break;
                    }

                    formFSBlock(shaderBlockFixed, shaderBlockConsts, shaderBlockInoutFS, shaderBlockFunctions, codeBlock, shaderBlockFuncdefs, textureCube, resultfs);
                    fssrcBlockDone = true;
                    continue;
                }

                error = "shader has unexpected block\n";
            }
        }
        else {
            error = "layout should either have vertex attributes or repeat > 0";
        }
        
        if (error.empty() && (vssrcBlockDone == false || fssrcBlockDone == false)) {
            error = "shader must have 'vssrc' and 'fssrc' blocks";
        }
        if (error.empty()) {
            return std::make_tuple(std::move(resultvs), std::move(resultfs), constBlockLength);
        }
        return {};
    }
}


