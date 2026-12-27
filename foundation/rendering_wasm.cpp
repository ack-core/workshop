
#ifdef PLATFORM_WASM
#include "util.h"
#include "rendering_wasm.h"
#include "shader.h"

#include <GLES3/gl3.h>

// From js
extern "C" {
    auto webgl_createProgram(const std::uint16_t *vsrc, std::size_t vlen, const std::uint16_t *fsrc, std::size_t flen, bool suppressErrors) -> WebGLId;
    auto webgl_createData(const void *layout, std::uint32_t layoutLen, const void *data, std::uint32_t dataLen, std::uint32_t stride, const std::uint32_t *idx, std::uint32_t icount) -> WebGLId;
    auto webgl_createTexture(GLenum format, GLenum internal, GLenum type, std::uint32_t sz, std::uint32_t w, std::uint32_t h, const std::uint32_t *mipAdds, std::uint32_t mipCount) -> WebGLId;
    auto webgl_createCubeTexture(GLenum format, GLenum internal, GLenum type, std::uint32_t sz, std::uint32_t w, std::uint32_t h, const std::uint8_t *faces) -> WebGLId;
    auto webgl_createTarget(GLenum format, GLenum internal, GLenum type, std::uint32_t w, std::uint32_t h, std::uint32_t count, bool enableDepth, std::uint32_t msaa, WebGLId *textures) -> WebGLId;
    void webgl_viewPort(std::uint32_t w, std::uint32_t h);
    void webgl_setScissor(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h);
    void webgl_setWireframe(bool enabled);
    void webgl_beginTarget(WebGLId target, WebGLId depth, GLenum cmask, float r, float g, float b, float a, float d);
    void webgl_endTarget(WebGLId target, WebGLId depth);
    void webgl_applyShader(WebGLId shader, std::uint32_t ztype, std::uint32_t btype);
    void webgl_applyConstants(std::uint32_t index, const void *drawConstants, std::uint32_t byteLength);
    void webgl_applyTexture(std::uint32_t index, WebGLId texture, int samplingType, bool cube);
    void webgl_drawDefault(WebGLId data, std::uint32_t start, std::uint32_t vertexCount, std::uint32_t instanceCount, GLenum topology);
    void webgl_drawIndexed(WebGLId data, std::uint32_t start, std::uint32_t indexCount, std::uint32_t instanceCount, GLenum topology);
    void webgl_drawWithRepeat(WebGLId data, std::uint32_t attrCount, std::uint32_t instanceCount, std::uint32_t vertexCount, std::uint32_t totalInstCount, std::uint32_t start, GLenum topology);
    void webgl_drawDynamic(const void *layout, std::uint32_t layoutLen, const void *data, std::uint32_t dataLen, std::uint32_t stride, const std::uint32_t *idx, std::uint32_t icount, std::uint32_t repeat, GLenum topology);
    void webgl_deleteProgram(WebGLId id);
    void webgl_deleteData(WebGLId id);
    void webgl_deleteTexture(WebGLId id);
    void webgl_deleteTarget(WebGLId id);
    void webgl_readPixels(std::uint8_t *dst, std::uint32_t w, std::uint32_t h);
}

namespace {
    static const GLenum g_topologies[] = {
        GL_POINTS,
        GL_LINES,
        GL_LINE_STRIP,
        GL_TRIANGLES,
        GL_TRIANGLE_STRIP
    };
    
    static const std::uint32_t FRAME_CONST_BINDING_INDEX = 0;
    static const std::uint32_t DRAW_CONST_BINDING_INDEX = 1;
    static const std::uint32_t VERTEX_IN_BINDING_START = 2;
    
    std::uint32_t roundTo4096(std::uint32_t value) {
        std::uint32_t result = ((value - std::uint32_t(1)) & ~std::uint32_t(4095)) + 4096;
        return result;
    }
    
    struct NativeVertexFormat {
        const char *nativeTypeName;
        std::uint32_t size;
        std::uint32_t components;
    }
    g_formatConversionTable[] = { // index is RenderShaderInputFormat value
        {"vec2",  4,  2},
        {"vec4",  8,  4},
        {"float", 4,  1},
        {"vec2",  8,  2},
        {"vec3",  12, 3},
        {"vec4",  16, 4},
        {"ivec2", 4,  2},
        {"ivec4", 8,  4},
        {"uvec2", 4,  2},
        {"uvec4", 8,  4},
        {"vec2",  4,  2},
        {"vec4",  8,  4},
        {"vec2",  4,  2},
        {"vec4",  8,  4},
        {"uvec4", 4,  4},
        {"vec4",  4,  4},
        {"int",   4,  1},
        {"ivec2", 8,  2},
        {"ivec3", 12, 3},
        {"ivec4", 16, 4},
        {"uint",  4,  1},
        {"uvec2", 8,  2},
        {"uvec3", 12, 3},
        {"uvec4", 16, 4},
    };

    struct NativeTextureFormat {
        GLenum format;
        GLenum internal;
        GLenum type;
        std::uint32_t size;
    }
    g_textureFormatTable[] = { // index is RenderTextureFormat value
        {GL_RED,   GL_R8,      GL_UNSIGNED_BYTE, 1},
        {GL_RED,   GL_R16F,    GL_HALF_FLOAT, 2},
        {GL_RED,   GL_R32F,    GL_FLOAT, 4},
        {GL_RG,    GL_RG8,     GL_UNSIGNED_BYTE, 2},
        {GL_RG,    GL_RG16F,   GL_HALF_FLOAT, 4},
        {GL_RG,    GL_RG32F,   GL_FLOAT, 8},
        {GL_RGBA,  GL_RGBA8,   GL_UNSIGNED_BYTE, 4},
        {GL_RGBA,  GL_RGBA16F, GL_HALF_FLOAT, 8},
        {GL_RGBA,  GL_RGBA32F, GL_FLOAT, 16},
    };

    std::weak_ptr<foundation::RenderingInterface> g_instance;
    foundation::RenderingInterface::StatInfo g_statistics;
    std::uint64_t g_frameVertexCount = 0;
}

namespace foundation {
    WASMShader::WASMShader(WebGLId shader, const InputLayout &layout, std::uint32_t constBufferLength)
        : _shader(shader)
        , _constBufferLength(constBufferLength)
        , _inputLayout(layout)
    {
        g_statistics.shadersCount++;
    }
    WASMShader::~WASMShader() {
        webgl_deleteProgram(_shader);
        g_statistics.shadersCount--;
    }
    const InputLayout &WASMShader::getInputLayout() const {
        return _inputLayout;
    }
    std::uint32_t WASMShader::getConstBufferLength() const {
        return _constBufferLength;
    }
    WebGLId WASMShader::getWebGLShader() const {
        return _shader;
    }
}

namespace foundation {
    WASMData::WASMData(WebGLId data, std::uint32_t vcount, std::uint32_t icount, std::uint32_t stride)
        : _data(data)
        , _vcount(vcount)
        , _icount(icount)
        , _stride(stride)
    {
        g_statistics.dataCount++;
    }
    WASMData::~WASMData() {
        webgl_deleteData(_data);
        g_statistics.dataCount--;
    }
    std::uint32_t WASMData::getVertexCount() const {
        return _vcount;
    }
    std::uint32_t WASMData::getIndexCount() const {
        return _icount;
    }
    std::uint32_t WASMData::getStride() const {
        return _stride;
    }
    WebGLId WASMData::getWebGLData() const {
        return _data;
    }
}

namespace foundation {
    WASMTexBase::WASMTexBase() {
        g_statistics.texturesCount++;
    }
    WASMTexBase::~WASMTexBase() {
        g_statistics.texturesCount--;
    }
    WASMTexture::WASMTexture(WebGLId texture, RenderTextureFormat fmt, std::uint32_t w, std::uint32_t h, std::uint32_t mipCount, bool cube)
        : _texture(texture)
        , _format(fmt)
        , _width(w)
        , _height(h)
        , _mipCount(mipCount)
        , _cube(cube)
    {
    }
    WASMTexture::~WASMTexture() {
        webgl_deleteTexture(_texture);
    }
    std::uint32_t WASMTexture::getWidth() const {
        return _width;
    }
    std::uint32_t WASMTexture::getHeight() const {
        return _height;
    }
    std::uint32_t WASMTexture::getMipCount() const {
        return _mipCount;
    }
    RenderTextureFormat WASMTexture::getFormat() const {
        return _format;
    }
    math::vector2f WASMTexture::getUVStart() const {
        return math::vector2f(0.0f, 0.0f);
    }
    math::vector2f WASMTexture::getUVSize() const {
        return math::vector2f(1.0f, 1.0f);
    }
    WebGLId WASMTexture::getWebGLTexture() const {
        return _texture;
    }
    bool WASMTexture::isCube() const {
        return _cube;
    }
    WASMAtlasTexture::WASMAtlasTexture(const RenderTexturePtr &base, std::uint32_t w, std::uint32_t h, const math::vector2f &uvStart, const math::vector2f &uvSize)
        : _base(std::static_pointer_cast<WASMTexBase>(base))
        , _width(w)
        , _height(h)
        , _uvStart(uvStart)
        , _uvSize(uvSize)
    {
    }
}

namespace foundation {
    WASMTarget::WASMTarget(WebGLId target, const WebGLId *textures, std::uint32_t count, WebGLId depth, RenderTextureFormat fmt, std::uint32_t w, std::uint32_t h, std::uint32_t msaa)
        : _target(target)
        , _count(count)
        , _width(w)
        , _height(h)
        , _msaa(msaa)
    {
        for (unsigned i = 0; i < count; i++) {
            _textures[i] = std::make_shared<RTTexture>(*this, fmt, textures[i]);
        }
        if (depth) {
            _depth = std::make_shared<RTTexture>(*this, RenderTextureFormat::R32F, depth);
        }
        g_statistics.targetsCount++;
    }
    WASMTarget::RTTexture::~RTTexture() {
        webgl_deleteTexture(_texture);
    }
    WASMTarget::~WASMTarget() {
        webgl_deleteTarget(_target);
        g_statistics.targetsCount--;
    }
    std::uint32_t WASMTarget::getWidth() const {
        return _width;
    }
    std::uint32_t WASMTarget::getHeight() const {
        return _height;
    }
    RenderTextureFormat WASMTarget::getFormat() const {
        return _textures[0]->getFormat();
    }
    std::uint32_t WASMTarget::getTextureCount() const {
        return _count;
    }
    const std::shared_ptr<RenderTexture> &WASMTarget::getTexture(unsigned index) const {
        return _textures[index];
    }
    const std::shared_ptr<RenderTexture> &WASMTarget::getDepth() const {
        return _depth;
    }
    std::uint32_t WASMTarget::getSampleCount() const {
        return _msaa;
    }
    WebGLId WASMTarget::getWebGLTarget() const {
        return _target;
    }
}

namespace foundation {
    WASMRendering::WASMRendering(const std::shared_ptr<PlatformInterface> &platform) : _platform(platform) {
        _platform->logMsg("[RENDER] Initialization : WebGL");
        _frameConstants = std::make_unique<FrameConstants>();
        _uploadBufferLength = 1024;
        _uploadBufferData = std::make_unique<std::uint8_t[]>(_uploadBufferLength);
        _platform->logMsg("[RENDER] Initialization : complete");
    }
    
    WASMRendering::~WASMRendering() {}
    
    void WASMRendering::updateFrameConstants(const math::transform3f &vp, const math::transform3f &svp, const math::transform3f &ivp, const math::vector3f &camPos, const math::vector3f &camDir) {
        _frameConstants->plmVPMatrix = vp;
        _frameConstants->stdVPMatrix = svp;
        _frameConstants->invVPMatrix = ivp;
        _frameConstants->cameraPosition.xyz = camPos;
        _frameConstants->cameraDirection.xyz = camDir;
    }
        
    RenderShaderPtr WASMRendering::createShader(const char *src, const InputLayout &layout, bool suppressErrors) {
        std::shared_ptr<RenderShader> result;
        std::string shaderName = std::to_string(std::hash<std::string>{}(src));
        
        struct ShaderSrc {
            std::unique_ptr<std::uint16_t[]> src;
            std::size_t length;
        }
        nativeShaderVS, nativeShaderFS;
        
        auto createNativeSrc = [](ShaderSrc &output, const std::string &src) {
            output.length = src.length();
            output.src = std::make_unique<std::uint16_t[]>(src.length());
            for (std::size_t i = 0; i < src.length(); i++) {
                output.src[i] = src[i];
            }
        };
        
        std::weak_ptr<RenderShader> &cached = _shaders[shaderName];
        if (RenderShaderPtr shader = cached.lock()) {
            return shader;
        }
        else {
            util::strstream input(src, strlen(src));
            std::string error;
            
            const auto &[vs, fs, constLength] = foundation::makePlatformShaderSource(src, layout, error);
            const std::string nativeShader = foundation::makeLines(vs + fs);
            
            if (error.empty()) {
                const std::string linedVS = foundation::makeLines(vs);
                const std::string linedFS = foundation::makeLines(fs);
                createNativeSrc(nativeShaderVS, linedVS);
                createNativeSrc(nativeShaderFS, linedFS);

                WebGLId webglShader = webgl_createProgram(nativeShaderVS.src.get(), nativeShaderVS.length, nativeShaderFS.src.get(), nativeShaderFS.length, suppressErrors);
                if (webglShader) {
                    result = std::make_shared<WASMShader>(webglShader, layout, constLength);
                }
            }
            else if (suppressErrors == false) {
                _platform->logError("[MetalRendering::createShader] shader error : %s\n", error.data());
            }
        }

        cached = result;
        return result;
    }
    
    RenderTexturePtr WASMRendering::createTexture(RenderTextureFormat format, std::uint32_t w, std::uint32_t h, const std::initializer_list<const void *> &mipsData) {
        RenderTexturePtr result = nullptr;
        
        if (w && h && mipsData.size()) {
            const NativeTextureFormat &fmt = g_textureFormatTable[int(format)];
            
            static_assert(sizeof(std::size_t) == sizeof(std::uint32_t), "that code assumes 32-bit webassembly environment");
            std::uint8_t *buffer = _getUploadBuffer(2 * w * h * fmt.size + 4 * mipsData.size());
            std::uint8_t *memory = buffer + 4 * mipsData.size();
            std::uint32_t *mptrs = reinterpret_cast<std::uint32_t *>(buffer);
            std::uint32_t offset = 0;
            
            for (std::size_t i = 0; i < mipsData.size(); i++) {
                std::uint32_t miplen = std::max(w >> i, 1u) * std::max(h >> i, 1u) * fmt.size;
                memcpy(memory + offset, mipsData.begin()[i], miplen);
                mptrs[i] = std::uint32_t(memory + offset);
                offset += miplen;
            }
            
            WebGLId webglTexture = webgl_createTexture(fmt.format, fmt.internal, fmt.type, fmt.size, w, h, mptrs, mipsData.size());
            result = std::make_shared<WASMTexture>(webglTexture, format, w, h, mipsData.size());
        }
        
        return result;
    }

    RenderTexturePtr WASMRendering::createCubeTexture(RenderTextureFormat format, std::uint32_t w, std::uint32_t h, const void *(&faceData)[6]) {
        RenderTexturePtr result = nullptr;

        if (w && h) {
            const NativeTextureFormat &fmt = g_textureFormatTable[int(format)];
            const std::uint32_t facelen = w * h * fmt.size;
            std::uint8_t *memory = _getUploadBuffer(6 * facelen);

            for (std::size_t i = 0; i < 6; i++) {
                memcpy(memory + i * facelen, faceData[i], facelen);
            }

            WebGLId webglTexture = webgl_createCubeTexture(fmt.format, fmt.internal, fmt.type, fmt.size, w, h, memory);
            result = std::make_shared<WASMTexture>(webglTexture, format, w, h, 1, true);
        }

        return result;
    }

    RenderTexturePtr WASMRendering::createAtlasTexture(const RenderTexturePtr &texture, const math::vector2i &start, const math::vector2i &size) {
        const math::vector2f uvPixel = texture->getUVSize() / math::vector2f(float(texture->getWidth()), float(texture->getHeight()));
        const math::vector2f uvStart = texture->getUVStart() + math::vector2f(float(start.x), float(start.y)) * uvPixel;
        const math::vector2f uvSize = math::vector2f(float(size.x), float(size.y)) * uvPixel;
        return std::make_shared<WASMAtlasTexture>(texture, size.x, size.y, uvStart, uvSize);
    }

    RenderTargetPtr WASMRendering::createRenderTarget(RenderTextureFormat format, std::uint32_t count, std::uint32_t w, std::uint32_t h, bool withZBuffer, std::uint32_t msaa) {
        RenderTargetPtr result = nullptr;

        if (count && w && h) {
            const NativeTextureFormat &fmt = g_textureFormatTable[int(format)];
            WebGLId *textureIds = reinterpret_cast<WebGLId *>(_getUploadBuffer(sizeof(WebGLId) * (count + 1)));
            msaa = std::clamp(msaa, 1u, 4u);
            WebGLId webglTarget = webgl_createTarget(fmt.format, fmt.internal, fmt.type, w, h, count, withZBuffer, msaa, textureIds);
            result = std::make_shared<WASMTarget>(webglTarget, &textureIds[1], count, textureIds[0], format, w, h, msaa);
        }
        
        return result;
    }
    
    RenderDataPtr WASMRendering::createData(const foundation::InputLayout &layout, const void *data, std::uint32_t vcnt, const std::uint32_t *indexes, std::uint32_t icnt) {
        RenderDataPtr result = nullptr;
        
        if (indexes && layout.repeat > 1) {
            _platform->logError("[WASMRendering::createData] Vertex repeat is incompatible with indexed data");
            return nullptr;
        }
        if (vcnt && layout.attributes.empty() == false) {
            const std::uint32_t stride = layout.getStride();
            std::uint8_t *memory = _getUploadBuffer(layout.attributes.size() + stride * vcnt);
            for (std::size_t i = 0; i < layout.attributes.size(); i++) {
                memory[i] = std::uint8_t(layout.attributes[i].format);
            }
            
            memcpy(memory + layout.attributes.size(), data, stride * vcnt);
            WebGLId webglData = webgl_createData(memory, layout.attributes.size(), memory + layout.attributes.size(), vcnt * stride, stride, indexes, icnt);
            result = std::make_shared<WASMData>(webglData, vcnt, icnt, stride);
        }
        
        return result;
    }
    
    math::vector2f WASMRendering::getBackBufferSize() const {
        return { _platform->getScreenWidth(), _platform->getScreenHeight() };
    }
    
    math::transform3f WASMRendering::getStdVPMatrix() const {
        return _frameConstants->stdVPMatrix;
    }
    
    void WASMRendering::forTarget(const RenderTargetPtr &target, const RenderTexturePtr &depth, const std::optional<math::color> &rgba, util::callback<void(RenderingInterface &)> &&pass) {
        const WASMTarget *platformTarget = static_cast<const WASMTarget *>(target.get());
        WebGLId platformDepth = 0;
        WebGLId glTarget = 0;
        GLenum cmask = 0;
        
        if (platformTarget) {
            _frameConstants->rtBounds.x = platformTarget->getWidth();
            _frameConstants->rtBounds.y = platformTarget->getHeight();
            glTarget = platformTarget->getWebGLTarget();
        }
        else {
            _frameConstants->rtBounds.x = _platform->getScreenWidth();
            _frameConstants->rtBounds.y = _platform->getScreenHeight();
        }
        
        if (depth && (platformTarget == nullptr || platformTarget->getSampleCount() == 1)) {
            platformDepth = static_cast<const WASMTexture *>(depth.get())->getWebGLTexture();
        }
        else {
            cmask = cmask | GL_DEPTH_BUFFER_BIT;
        }
        if (rgba.has_value()) {
            cmask = cmask | GL_COLOR_BUFFER_BIT;
            webgl_beginTarget(glTarget, platformDepth, cmask, rgba->r, rgba->g, rgba->b, rgba->a, 0.0f);
        }
        else {
            webgl_beginTarget(glTarget, platformDepth, cmask, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        }
        
        webgl_viewPort(_frameConstants->rtBounds.x, _frameConstants->rtBounds.y);
        webgl_applyConstants(FRAME_CONST_BINDING_INDEX, _frameConstants.get(), sizeof(FrameConstants));
        _isForTarget = true;
        
        pass(*this);
        
        _isForTarget = false;
        _currentShader = nullptr;
        webgl_endTarget(glTarget, platformDepth);
    }
    
    void WASMRendering::applyShader(const RenderShaderPtr &shader, foundation::RenderTopology topology, BlendType blendType, DepthBehavior depthBehavior) {
        if (_isForTarget && shader) {
            _topology = topology;
            _currentShader = std::static_pointer_cast<WASMShader>(shader);
            webgl_applyShader(_currentShader->getWebGLShader(), std::uint32_t(depthBehavior), std::uint32_t(blendType));
        }
    }

    void WASMRendering::applyTextures(const std::initializer_list<std::pair<RenderTexturePtr, SamplerType>> &textures) {
        if (_currentShader) {
            for (std::size_t i = 0; i < textures.size(); i++) {
                const WASMTexBase *platformTexture = static_cast<const WASMTexBase *>(textures.begin()[i].first.get());
                webgl_applyTexture(i, platformTexture ? platformTexture->getWebGLTexture() : 0, int(textures.begin()[i].second), platformTexture && platformTexture->isCube());
            }
        }
    }
    
    void WASMRendering::applyTextures(const std::vector<std::pair<RenderTexturePtr, SamplerType>> &textures) {
        if (_currentShader) {
            for (std::size_t i = 0; i < textures.size(); i++) {
                const WASMTexBase *platformTexture = static_cast<const WASMTexBase *>(textures.begin()[i].first.get());
                webgl_applyTexture(i, platformTexture ? platformTexture->getWebGLTexture() : 0, int(textures.begin()[i].second), platformTexture && platformTexture->isCube());
            }
        }
    }

    void WASMRendering::applyShaderConstants(const void *constants) {
        if (_currentShader) {
            const std::uint32_t requiredLength = _currentShader->getConstBufferLength();

            if (requiredLength) {
                std::uint8_t *buffer = _getUploadBuffer(requiredLength);
                memcpy(buffer, constants, _currentShader->getConstBufferLength());
                webgl_applyConstants(DRAW_CONST_BINDING_INDEX, buffer, _currentShader->getConstBufferLength());
            }
        }
    }

    void WASMRendering::setWireframeEnabled(bool enabled) {
        webgl_setWireframe(enabled);
    }

    void WASMRendering::setCullingRect(const math::vector2f &lt, const math::vector2f &rb) {
        webgl_setScissor(std::int32_t(lt.x), std::int32_t(lt.y), std::max(0, std::int32_t(rb.x - lt.x)), std::max(0, std::int32_t(rb.y - lt.y)));
    }

    void WASMRendering::draw(std::uint32_t vertexCount) {
        if (_currentShader) {
            const InputLayout &layout = _currentShader->getInputLayout();
            
            if (layout.repeat > 1) {
                webgl_drawDefault(0, 0, layout.repeat, vertexCount, g_topologies[int(_topology)]);
                g_frameVertexCount += layout.repeat * vertexCount;
            }
            else {
                webgl_drawDefault(0, 0, vertexCount, 1, g_topologies[int(_topology)]);
                g_frameVertexCount += vertexCount;
            }
        }
    }
    
    void WASMRendering::draw(const RenderDataPtr &inputData, std::uint32_t instanceCount, std::uint32_t start, std::uint32_t count) {
        const WASMData *platformData = static_cast<const WASMData *>(inputData.get());

        if (_currentShader && platformData) {
            const InputLayout &layout = _currentShader->getInputLayout();
            const WebGLId id = platformData->getWebGLData();
            const bool indexed = layout.repeat <= 1 && platformData->getIndexCount();
            const std::uint32_t total = indexed ? platformData->getIndexCount() : platformData->getVertexCount();
            start = std::min(start, total);
            count = std::min(count, total - start);

            if (layout.repeat > 1) {
                webgl_drawWithRepeat(id, std::uint32_t(layout.attributes.size()), instanceCount, layout.repeat, count * instanceCount, start, g_topologies[int(_topology)]);
                g_frameVertexCount += layout.repeat * count * instanceCount;
            }
            else {
                if (indexed) {
                    webgl_drawIndexed(id, start, count, instanceCount, g_topologies[int(_topology)]);
                }
                else {
                    webgl_drawDefault(id, start, count, instanceCount, g_topologies[int(_topology)]);
                }
                g_frameVertexCount += count * instanceCount;
            }
        }
    }
    
    void WASMRendering::draw(const void *data, std::uint32_t vcnt, const std::uint32_t *indexes, std::uint32_t icnt) {
        if (_currentShader) {
            const InputLayout &layout = _currentShader->getInputLayout();

            if (vcnt && layout.attributes.empty() == false) {
                const std::uint32_t stride = layout.getStride();
                std::uint8_t *memory = _getUploadBuffer(layout.attributes.size() + stride * vcnt);
                for (std::size_t i = 0; i < layout.attributes.size(); i++) {
                    memory[i] = std::uint8_t(layout.attributes[i].format);
                }
                
                memcpy(memory + layout.attributes.size(), data, stride * vcnt);
                webgl_drawDynamic(memory, layout.attributes.size(), memory + layout.attributes.size(), vcnt * stride, stride, indexes, icnt, layout.repeat, g_topologies[int(_topology)]);
                g_frameVertexCount += layout.repeat > 1 ? layout.repeat * vcnt : (indexes ? icnt : vcnt);
            }
        }
    }
    
    std::unique_ptr<std::uint8_t[]> WASMRendering::presentFrame() {
        for (std::size_t i = 0; i < MAX_TEXTURES; i++) {
            webgl_applyTexture(i, 0, 0, false);
            webgl_applyTexture(i, 0, 0, true);
        }

        g_statistics.frameId++;
        g_statistics.lastFrameVertices = g_frameVertexCount;
        g_frameVertexCount = 0;

#if defined(IS_TESTS)
        auto pixels = std::make_unique<std::uint8_t[]>(TESTING_RENDER_WIDTH * TESTING_RENDER_HEIGHT * 4);
        webgl_readPixels(pixels.get(), TESTING_RENDER_WIDTH, TESTING_RENDER_HEIGHT);
        return pixels;
#else
        return nullptr;
#endif
    }

    auto WASMRendering::getStatistics() const -> const StatInfo & {
        g_statistics.objectsCount = g_statistics.shadersCount + g_statistics.texturesCount + g_statistics.targetsCount + g_statistics.dataCount;
        return g_statistics;
    }

    std::uint8_t *WASMRendering::_getUploadBuffer(std::size_t requiredLength) {
        if (requiredLength > _uploadBufferLength) {
            _uploadBufferLength = roundTo4096(requiredLength);
            _uploadBufferData = std::make_unique<std::uint8_t[]>(_uploadBufferLength);
        }
        
        return _uploadBufferData.get();
    }
    
}

namespace foundation {
    std::shared_ptr<RenderingInterface> RenderingInterface::instance(const std::shared_ptr<PlatformInterface> &platform) {
        std::shared_ptr<RenderingInterface> result;

        if (g_instance.use_count() == 0) {
            g_instance = result = std::make_shared<WASMRendering>(platform);
        }
        else {
            result = g_instance.lock();
        }

        return result;
    }
}

#endif // PLATFORM_WASM
