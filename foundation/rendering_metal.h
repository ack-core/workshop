
#include "rendering.h"
#include <MetalKit/MetalKit.h>
#include <unordered_map>
#include <unordered_set>

namespace foundation {
    class MetalShader : public RenderShader {
    public:
        MetalShader(const std::string &name, const InputLayout &layout, id<MTLLibrary> library, std::uint32_t constBufferLength);
        ~MetalShader() override;
        
        const InputLayout &getInputLayout() const override;
        
        id<MTLFunction> getVertexShader() const;
        id<MTLFunction> getFragmentShader() const;
        
        std::uint32_t getConstBufferLength() const override;
        const std::string &getName() const;
        
    private:
        const std::string _name;
        const InputLayout _layout;
        const std::uint32_t _constBufferLength;
        
        id<MTLLibrary> _library;
    };

    class MetalTexBase : public RenderTexture {
    public:
        MetalTexBase();
        ~MetalTexBase() override;
        virtual id<MTLTexture> getNativeTexture() const = 0;
    };

    class MetalTexture : public MetalTexBase {
    public:
        MetalTexture(id<MTLTexture> texture, RenderTextureFormat fmt, std::uint32_t w, std::uint32_t h, std::uint32_t mipCount, const math::vector2f &uvStart = {0.0f, 0.0f}, const math::vector2f &uvSize = {1.0f, 1.0f});
        ~MetalTexture() override;
        
        std::uint32_t getWidth() const override;
        std::uint32_t getHeight() const override;
        std::uint32_t getMipCount() const override;
        
        RenderTextureFormat getFormat() const override;
        math::vector2f getUVStart() const override;
        math::vector2f getUVSize() const override;
        id<MTLTexture> getNativeTexture() const override;

    private:
        RenderTextureFormat _format;
        id<MTLTexture> _texture;

        std::uint32_t _width;
        std::uint32_t _height;
        std::uint32_t _mipCount;
        math::vector2f _uvStart;
        math::vector2f _uvSize;
    };

    class MetalTarget : public RenderTarget {
    public:
        class RTTexture : public MetalTexBase {
        public:
            RTTexture(MetalTarget &target, RenderTextureFormat format, id<MTLTexture> texture) : _target(target), _format(format), _texture(texture) {}
            ~RTTexture() override { _texture = nil; }
            
            std::uint32_t getWidth() const override { return _target._width; }
            std::uint32_t getHeight() const override { return _target._height; }
            std::uint32_t getMipCount() const override { return 1; }
            RenderTextureFormat getFormat() const override { return _format; }
            math::vector2f getUVStart() const override { return math::vector2f(0.0f, 0.0f); }
            math::vector2f getUVSize() const override { return math::vector2f(1.0f, 1.0f); }
            id<MTLTexture> getNativeTexture() const override { return _texture; }

        private:
            const MetalTarget &_target;
            const RenderTextureFormat _format;
            id<MTLTexture> _texture;
        };

        MetalTarget(__strong id<MTLTexture> *targets, __strong id<MTLTexture> *msaaTargets, std::uint32_t count, id<MTLTexture> depth, RenderTextureFormat fmt, std::uint32_t w, std::uint32_t h, std::uint32_t msaa);
        ~MetalTarget() override;

        std::uint32_t getWidth() const override;
        std::uint32_t getHeight() const override;

        RenderTextureFormat getFormat() const override;
        std::uint32_t getTextureCount() const override;

        const std::shared_ptr<RenderTexture> &getTexture(unsigned index) const override;
        const std::shared_ptr<RenderTexture> &getDepth() const override;
        std::uint32_t getSampleCount() const override;

        id<MTLTexture> getColorAttachment(unsigned index) const;
        id<MTLTexture> getDepthAttachment() const;

    private:
        std::shared_ptr<RenderTexture> _textures[RenderTarget::MAX_TEXTURE_COUNT] = {nullptr};
        std::shared_ptr<RenderTexture> _depth = nullptr;
        id<MTLTexture> _colorAttachments[RenderTarget::MAX_TEXTURE_COUNT] = {nil};
        id<MTLTexture> _depthAttachment = nil;
        std::uint32_t _count;
        std::uint32_t _width;
        std::uint32_t _height;
        std::uint32_t _msaa;
    };
    
    class MetalData : public RenderData {
    public:
        MetalData(id<MTLBuffer> vdata, id<MTLBuffer> indexes, std::uint32_t vcnt, std::uint32_t icnt, std::uint32_t stride);
        ~MetalData() override;
        
        std::uint32_t getVertexCount() const override;
        std::uint32_t getIndexCount() const override;
        std::uint32_t getStride() const override;

        id<MTLBuffer> getVertexes() const;
        id<MTLBuffer> getIndexes() const;
        
    private:
        id<MTLBuffer> _vertices;
        id<MTLBuffer> _indexes;
        std::uint32_t _vcount;
        std::uint32_t _icount;
        std::uint32_t _stride;
    };
    
    class MetalRendering final : public RenderingInterface {
    public:
        MetalRendering(const std::shared_ptr<PlatformInterface> &platform);
        ~MetalRendering() override;
        
        void updateFrameConstants(const math::transform3f &vp, const math::transform3f &svp, const math::transform3f &ivp, const math::vector3f &camPos, const math::vector3f &camDir) override;
        
        RenderShaderPtr createShader(const char *src, const InputLayout &layout, bool suppressErrors) override;
        RenderTexturePtr createTexture(RenderTextureFormat format, std::uint32_t w, std::uint32_t h, const std::initializer_list<const void *> &mipsData) override;
        RenderTexturePtr createCubeTexture(RenderTextureFormat format, std::uint32_t w, std::uint32_t h, const void *(&faceData)[6]) override;
        RenderTexturePtr createAtlasTexture(const RenderTexturePtr &texture, const math::vector2i &start, const math::vector2i &size) override;
        RenderTargetPtr createRenderTarget(RenderTextureFormat format, std::uint32_t textureCount, std::uint32_t w, std::uint32_t h, bool withZBuffer, std::uint32_t msaa) override;
        RenderDataPtr createData(const InputLayout &layout, const void *data, std::uint32_t vcnt, const std::uint32_t *indexes, std::uint32_t icnt) override;
        
        auto getBackBufferSize() const -> math::vector2f override;
        auto getStdVPMatrix() const -> math::transform3f override;
        
        void forTarget(const RenderTargetPtr &target, const RenderTexturePtr &depth, const std::optional<math::color> &rgba, util::callback<void(RenderingInterface &)> &&pass) override;
        void applyShader(const RenderShaderPtr &shader, foundation::RenderTopology topology, BlendType blendType, DepthBehavior depthBehavior) override;
        void applyTextures(const std::initializer_list<std::pair<RenderTexturePtr, SamplerType>> &textures) override;
        void applyTextures(const std::vector<std::pair<RenderTexturePtr, foundation::SamplerType>> &textures) override;
        void applyShaderConstants(const void *constants) override;
        void setWireframeEnabled(bool enabled) override;
        void setCullingRect(const math::vector2f &lt, const math::vector2f &rb) override;
        
        void draw(std::uint32_t vertexCount) override;
        void draw(const RenderDataPtr &inputData, std::uint32_t instanceCount, std::uint32_t start, std::uint32_t count) override;
        void draw(const void *data, std::uint32_t vcnt, const std::uint32_t *indexes = nullptr, std::uint32_t icnt = 0) override;
        auto presentFrame() -> std::unique_ptr<std::uint8_t[]> override;
        auto getStatistics() const -> const StatInfo & override;

    private:
        void _initializeDefaultRenderPassDescriptor(MTLRenderPassDescriptor *renderPassDescriptor, const math::color &clear);
        bool _appendConstantBuffer(const void *buffer, std::uint32_t size, std::uint32_t index);
        void _finishRenderCommandEncoder();
        void _applyTextures(const std::pair<RenderTexturePtr, foundation::SamplerType> *textures, std::size_t size);
        
        static const std::uint32_t BUFFERED_FRAMES_MAX = 3;
        static const std::uint32_t CONSTANT_BUFFER_OFFSET_MAX = 1024 * 1024;
        static const std::uint32_t DYNAMIC_BUFFER_OFFSET_MAX = 1024 * 1024;

        struct FrameConstants {
            math::transform3f plmVPMatrix = math::transform3f::identity();
            math::transform3f stdVPMatrix = math::transform3f::identity();
            math::transform3f invVPMatrix = math::transform3f::identity();
            math::vector4f cameraPosition = math::vector4f(0, 0, 0, 1);
            math::vector4f cameraDirection = math::vector4f(1, 0, 0, 0);
            math::vector4f rtBounds = {0, 0, 0, 0};
        }
        _frameConstants;
        
        const std::shared_ptr<PlatformInterface> _platform;
        MTKView *_view = nil;
        
        id<MTLDevice> _device = nil;
        id<MTLCommandQueue> _commandQueue = nil;
        dispatch_semaphore_t _frameBufferingSemaphore;
        
        std::unordered_map<std::string, std::weak_ptr<RenderShader>> _shaders;
        std::unordered_map<std::string, id<MTLRenderPipelineState>> _renderPipelineStates;
        
        id<MTLSamplerState> _samplerStates[2];
        id<MTLDepthStencilState> _depthStates[4];
        
        RenderShaderPtr _currentShader;
        RenderTargetPtr _currentTarget;
        RenderTopology  _currentTopology;
        
        id<MTLCommandBuffer> _currentCommandBuffer = nil;
        id<MTLRenderCommandEncoder> _currentRenderCommandEncoder = nil;
        id<MTLComputeCommandEncoder> _currentComputeCommandEncoder = nil;
        
        id<MTLBuffer> _constantsBuffers[BUFFERED_FRAMES_MAX];
        std::uint32_t _constantsBuffersIndex = 0;
        std::uint32_t _constantsBufferOffset = 0;
        
        id<MTLBuffer> _dynamicBuffers[BUFFERED_FRAMES_MAX];
        std::uint32_t _dynamicBuffersIndex = 0;
        std::uint32_t _dynamicBufferOffset = 0;
        
        bool _isForTarget = false;
        bool _isWireframe = false;
    };
}
