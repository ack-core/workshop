
#include "fontatlas_provider.h"
#include "thirdparty/stb_mini_ttf/stb_mini_ttf.h"

#include <list>
#include <set>
#include <unordered_map>

namespace {
    static const int ATLAS_SIZE = 512;
    static const int ATLAS_SPACE = 10;

    std::uint32_t utf8ToUTF16(const char *utf8Char, std::uint32_t &utf8Len) {
        const std::uint8_t *src = (const std::uint8_t *)utf8Char;
        std::uint32_t length = 1;
        std::uint32_t result = *src++;

        if ((result & 0x80) != 0) {
            if((result & 0xe0) == 0xc0) {
                result = (result & 0x1f) << 6;
                result |= (*src++ & 0x3f);
                length++;
            }
            else if ((result & 0xf0) == 0xe0) {
                result = (result & 0x0f) << 12;
                result |= (*src++ & 0x3f) << 6;
                result |= (*src++ & 0x3f);
                length += 2;
            }
            else if ((result & 0xf8) == 0xf0) {
                result = (result & 0x07) << 18;
                result |= (*src++ & 0x3f) << 12;
                result |= (*src++ & 0x3f) << 6;
                result |= (*src++ & 0x3f);
                length += 3;
            }
        }

        utf8Len = length;
        return result < 0xffff ? result : 0x25A1;
    }

    float ceilfloat(float x) {
        return (float)(int)x + (x > (float)(int)x);
    }
    float floorfloat(float x) {
        return (float)(int)x - (x < (float)(int)x);
    }
    float roundfloat(float x) {
        return (float)(int)(x + (x >= 0 ? 0.5f : -0.5f));
    }

    std::uint64_t makeKey(std::uint32_t u16ch, std::uint8_t blur) {
        return (std::uint64_t(blur) << 56) | std::uint64_t(u16ch);
    }
    std::uint32_t getU16Ch(std::uint64_t key) {
        return std::uint32_t(key & 0xffffffff);
    }
    std::uint8_t getBlur(std::uint64_t key) {
        return std::uint8_t(key >> 56);
    }

    foundation::RenderTexturePtr g_empty;
}

namespace resource {
    class FontAtlasProviderImpl : public std::enable_shared_from_this<FontAtlasProviderImpl>, public FontAtlasProvider {
    public:
        struct FontAtlas {
            struct CharInfo {
                math::vector2f txLT;
                math::vector2f txRB;
                math::vector2f pxSize;
                float advance = 0.0f;
                float lsb = 0.0f;
                float voffset = 0.0f;
                std::uint32_t u16ch = 0;
                std::uint8_t blur = 0;
            };
            
            // --- used from worker thread ---
            ByteDataPtr txdata;
            int offsetX = ATLAS_SPACE;
            int offsetY = ATLAS_SPACE;
            int rowTop = 1;
            int rowBottom = 0;

            // --- used from main thread ---
            std::unordered_map<std::uint64_t, CharInfo> chars;
            foundation::RenderTexturePtr texture = nullptr;
            std::uint8_t fontSize = 0;
            float baseLine = 0.0f;
        };
        
    public:
        FontAtlasProviderImpl(const foundation::PlatformInterfacePtr &platform, const foundation::RenderingInterfacePtr &rendering);
        ~FontAtlasProviderImpl() override;
        
        auto getTextWidth(const char *text, std::uint8_t fontSize) const -> math::vector2f override;
        void prepareFontAtlas(const char *text, std::uint8_t fontSize, std::uint8_t blur, util::callback<void()> &&completion) override;
        auto getTextFontAtlas(const char *text, std::uint8_t fontSize, std::uint8_t blur, std::vector<resource::FontCharInfo> &outInfo) -> const foundation::RenderTexturePtr & override;
        void update(float dtSec) override;
        
    private:
        FontAtlas *_collectChars(const char *text, std::uint8_t fontSize, std::uint8_t blur, std::vector<FontCharInfo> &readyChars, std::set<std::uint64_t> &toLoad);
        
    private:
        const std::shared_ptr<foundation::PlatformInterface> _platform;
        const std::shared_ptr<foundation::RenderingInterface> _rendering;
        ByteDataPtr _ttfData;
        std::size_t _ttfLen;
        
        stbtt_fontinfo _ttfInfo;
        
        struct QueueEntry {
            std::string text;
            std::uint8_t fontSize;
            std::uint8_t blur;
            util::callback<void()> callback;
        };
        
        std::list<FontAtlas> _atlases;
        std::list<QueueEntry> _callsQueue;
        bool _asyncInProgress;
    };
    
    FontAtlasProviderImpl::FontAtlasProviderImpl(
        const std::shared_ptr<foundation::PlatformInterface> &platform,
        const foundation::RenderingInterfacePtr &rendering
    )
    : _platform(platform)
    , _rendering(rendering)
    , _ttfLen(0)
    , _asyncInProgress(false)
    {
    }
    
    FontAtlasProviderImpl::~FontAtlasProviderImpl() {
    
    }
    
    math::vector2f FontAtlasProviderImpl::getTextWidth(const char *text, std::uint8_t size) const {
        if (_ttfData == nullptr) {
            _platform->logError("[FontAtlasProviderImpl::getTextWidth] '%s' is not loaded\n", FONT_TTF);
            return {};
        }

        const float scale = stbtt_ScaleForMappingEmToPixels(&_ttfInfo, float(size));
        float result = 0.0f;
                
        for (const char *src = text; *src; ) {
            std::uint32_t len = 0;
            const std::uint32_t u16ch = utf8ToUTF16(src, len);
            
            const int glyph = stbtt_FindGlyphIndex(&_ttfInfo, u16ch);
            if (glyph != 0) {
                int iadvance, ilsb;
                stbtt_GetGlyphHMetrics(&_ttfInfo, glyph, &iadvance, &ilsb);
                result += ceilfloat(scale * float(iadvance));
            }
            
            src += len;
        }
        
        return math::vector2f(result, float(size));
    }
    
    void FontAtlasProviderImpl::prepareFontAtlas(const char *text, std::uint8_t fontSize, std::uint8_t blur, util::callback<void()> &&completion) {
        if (_asyncInProgress || _ttfData == nullptr) {
            _callsQueue.emplace_back(QueueEntry{
                .text = text,
                .fontSize = fontSize,
                .blur = blur,
                .callback = std::move(completion)
            });

            if (_asyncInProgress == false) {
                _asyncInProgress = true;
                _platform->loadFile(FONT_TTF, [weak = weak_from_this()](ByteDataPtr &&data, std::size_t size) {
                    if (std::shared_ptr<FontAtlasProviderImpl> self = weak.lock()) {
                        self->_ttfData = std::move(data);
                        self->_ttfLen = size;

                        if (self->_ttfData == nullptr || stbtt_InitFont(&self->_ttfInfo, self->_ttfData.get(), 0) == 0) {
                            self->_platform->logError("[FontAtlasProviderImpl::prepareFontAtlas] '%s' is not valid true type file\n", FONT_TTF);
                            self->_ttfData = nullptr;

                            for (QueueEntry &entry : std::exchange(self->_callsQueue, {})) {
                                entry.callback();
                            }
                        }

                        self->_asyncInProgress = false;
                    }
                });
            }
            return;
        }
        
        std::vector<FontCharInfo> readyChars;
        std::set<std::uint64_t> toLoad;
        FontAtlas *suitable = _collectChars(text, fontSize, blur, readyChars, toLoad);
        
        if (toLoad.empty()) {
            completion();
        }
        else {
            _asyncInProgress = true;
            
            struct AsyncContext {
                std::unordered_map<std::uint64_t, FontAtlas::CharInfo> resultChars;
            };
            
            if (suitable == nullptr) {
                const float scale = stbtt_ScaleForMappingEmToPixels(&_ttfInfo, float(fontSize));
                int ascent, descent, lineGap;
                stbtt_GetFontVMetrics(&_ttfInfo, &ascent, &descent, &lineGap);
                
                FontAtlas *newAtlas = &_atlases.emplace_front();
                newAtlas->baseLine = roundfloat(float(ascent) * scale);
                newAtlas->fontSize = fontSize;
                newAtlas->txdata = std::make_unique<std::uint8_t[]>(ATLAS_SIZE * ATLAS_SIZE);
                suitable = newAtlas;
            }
            
            _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<AsyncContext>>([weak = weak_from_this(), toLoad = std::move(toLoad), suitable, fontSize](AsyncContext &ctx) {
                if (std::shared_ptr<FontAtlasProviderImpl> self = weak.lock()) {
                    //--- worker thread ---
                    const stbtt_fontinfo *ttf = &self->_ttfInfo;
                    const float scale = stbtt_ScaleForMappingEmToPixels(ttf, float(fontSize));
                    
                    int ascent, descent, lineGap;
                    stbtt_GetFontVMetrics(ttf, &ascent, &descent, &lineGap);
                    int lineHeight = int(float(ascent - descent) * scale);
                    
                    for (std::uint64_t key : toLoad) {
                        const std::uint16_t u16ch = std::uint16_t(key);
                        const std::uint8_t blur = getBlur(key);
                        int glyph = stbtt_FindGlyphIndex(ttf, u16ch);
                        if (glyph != 0) {
                            int ix0 = 0, ix1 = 0, iy0 = 0, iy1 = 0, iadvance, ilsb;

                            stbtt_GetGlyphBitmapBox(ttf, glyph, scale, scale, &ix0, &iy0, &ix1, &iy1);
                            stbtt_GetGlyphHMetrics(ttf, glyph, &iadvance, &ilsb);
                            
                            ix0 -= blur; ix1 += blur;
                            iy0 -= blur; iy1 += blur;

                            if (suitable->offsetX + ix1 - ix0 + 1 >= ATLAS_SIZE - ATLAS_SPACE) {
                                suitable->offsetX = 10;
                                suitable->offsetY = suitable->offsetY + lineHeight;
                                suitable->rowTop = suitable->rowBottom + 1;
                            }
                            const int startY = std::max(suitable->offsetY + int(ceilfloat(suitable->baseLine)) + iy0, suitable->rowTop);
                            if (startY + iy1 - iy0 >= ATLAS_SIZE - ATLAS_SPACE) { // TODO: atlas growing 4096x32 -> 4096x64 ...
                                self->_platform->logError("[FontAtlasProviderImpl::getTextFontAtlas] Atlas overflow");
                                return;
                            }
                            
                            FontAtlas::CharInfo &chInfo = ctx.resultChars.emplace(makeKey(u16ch, blur), FontAtlas::CharInfo{}).first->second;
                            chInfo.advance = ceilfloat(scale * float(iadvance));
                            chInfo.lsb = floorfloat(scale * float(ilsb));
                            chInfo.pxSize = math::vector2f(float(ix1 - ix0), float(iy1 - iy0));
                            chInfo.txLT = math::vector2f(float(suitable->offsetX), float(startY)) / float(ATLAS_SIZE);
                            chInfo.txRB = chInfo.txLT + chInfo.pxSize / float(ATLAS_SIZE);
                            chInfo.voffset = suitable->baseLine + float(iy0);
                            chInfo.u16ch = u16ch;
                            chInfo.blur = blur;

                            if (ix1 > ix0 && iy1 > iy0) {
                                int startX = suitable->offsetX;
                                int glyphW = ix1 - ix0 - 2 * blur;
                                int glyphH = iy1 - iy0 - 2 * blur;
                                std::vector<std::uint8_t> glyphData(glyphW * glyphH);
                                stbtt_MakeGlyphBitmap(ttf, glyphData.data(), glyphW, glyphH, glyphW, scale, scale, glyph);

                                auto stampGlyph = [&]() {
                                    for (int gY = 0; gY < glyphH; gY++) {
                                        for (int gX = 0; gX < glyphW; gX++) {
                                            std::uint8_t &px = *(suitable->txdata.get() + (startY + blur + gY) * ATLAS_SIZE + (startX + blur + gX));
                                            px = std::max(px, glyphData[gY * glyphW + gX]);
                                        }
                                    }
                                };

                                stampGlyph();

                                for (int b = 0; b < blur; b++) {
                                    for (int bY = startY; bY < startY + iy1 - iy0; bY++) {
                                        for (int bX = startX; bX < startX + ix1 - ix0; bX++) {
                                            std::uint8_t &bpx = *(suitable->txdata.get() + bY * ATLAS_SIZE + bX);
                                            int sum = 0;
                                            sum += *(suitable->txdata.get() + (bY - 1) * ATLAS_SIZE + (bX - 1));
                                            sum += *(suitable->txdata.get() + (bY - 1) * ATLAS_SIZE + (bX + 1));
                                            sum += *(suitable->txdata.get() + (bY + 1) * ATLAS_SIZE + (bX - 1));
                                            sum += *(suitable->txdata.get() + (bY + 1) * ATLAS_SIZE + (bX + 1));
                                            sum += *(suitable->txdata.get() + (bY - 1) * ATLAS_SIZE + (bX + 0));
                                            sum += *(suitable->txdata.get() + (bY + 1) * ATLAS_SIZE + (bX + 0));
                                            sum += *(suitable->txdata.get() + (bY + 0) * ATLAS_SIZE + (bX - 1));
                                            sum += *(suitable->txdata.get() + (bY + 0) * ATLAS_SIZE + (bX + 1));
                                            bpx = std::max(bpx, std::uint8_t(sum >> 3));
                                        }
                                    }

                                    stampGlyph();
                                }
                                
                                suitable->offsetX += ix1 - ix0 + 1;
                                suitable->rowBottom = std::max(suitable->rowBottom, startY + iy1 - iy0);
                            }
                        }
                        else {
                            FontAtlas::CharInfo &chInfo = ctx.resultChars.emplace(makeKey(u16ch, blur), FontAtlas::CharInfo{}).first->second;
                            chInfo.u16ch = u16ch;
                            chInfo.blur = blur;
                        }
                    }
                    //--- worker thread ---
                }
            },
            [weak = weak_from_this(), txt = std::string(text), fontSize, blur, suitable, completion = std::move(completion)](AsyncContext &ctx) mutable {
                if (std::shared_ptr<FontAtlasProviderImpl> self = weak.lock()) {
                    suitable->chars.merge(ctx.resultChars);
                    suitable->texture = self->_rendering->createTexture(foundation::RenderTextureFormat::R8UN, ATLAS_SIZE, ATLAS_SIZE, { suitable->txdata.get() });
                    self->_asyncInProgress = false;
                    completion();
                }
            }));
        }

    }
    
    const foundation::RenderTexturePtr &FontAtlasProviderImpl::getTextFontAtlas(const char *text, std::uint8_t fontSize, std::uint8_t blur, std::vector<resource::FontCharInfo> &outInfo) {
        if (_ttfData == nullptr) {
            _platform->logError("[FontAtlasProviderImpl::getTextFontAtlas] '%s' is not loaded\n", FONT_TTF);
            return g_empty;
        }

        std::vector<FontCharInfo> readyChars;
        std::set<std::uint64_t> toLoad;
        FontAtlas *suitable = _collectChars(text, fontSize, blur, readyChars, toLoad);
        if (toLoad.empty()) {
            outInfo = std::move(readyChars);
            return suitable ? suitable->texture : g_empty;
        }
        else {
            _platform->logError("[FontAtlasProviderImpl::getTextFontAtlas] Missing pre-cached entries for the text '%s'", text);
        }
        
        return g_empty;
    }
    
    FontAtlasProviderImpl::FontAtlas *FontAtlasProviderImpl::_collectChars(const char *text, std::uint8_t fontSize, std::uint8_t blur, std::vector<FontCharInfo> &readyChars, std::set<std::uint64_t> &toLoad) {
        FontAtlas *suitable = nullptr;

        for (auto atlasIt = _atlases.begin(); atlasIt != _atlases.end(); ++atlasIt) {
            if (atlasIt->fontSize == fontSize) {
                suitable = &(*atlasIt);
                break;
            }
        }
        
        for (const char *src = text; *src; ) {
            std::uint32_t len = 0;
            std::uint32_t u16ch = utf8ToUTF16(src, len);

            if (suitable) {
                auto index = suitable->chars.find(makeKey(u16ch, blur));
                if (index != suitable->chars.end()) {
                    readyChars.emplace_back(FontCharInfo {
                        .txLT = index->second.txLT,
                        .txRB = index->second.txRB,
                        .pxSize = index->second.pxSize,
                        .advance = index->second.advance,
                        .lsb = index->second.lsb,
                        .voffset = index->second.voffset,
                        .u16ch = u16ch
                    });
                }
                else {
                    toLoad.emplace(makeKey(u16ch, blur));
                }
            }
            else {
                toLoad.emplace(makeKey(u16ch, blur));
            }

            if (blur && (suitable == nullptr || suitable->chars.count(makeKey(u16ch, 0)) == 0)) {
                toLoad.emplace(makeKey(u16ch, 0));
            }

            src += len;
        }
        
        return suitable;
    }
    
    void FontAtlasProviderImpl::update(float dtSec) {
        while (_asyncInProgress == false && _callsQueue.size()) {
            QueueEntry entry = std::move(_callsQueue.front());
            _callsQueue.pop_front();
            prepareFontAtlas(entry.text.data(), entry.fontSize, entry.blur, std::move(entry.callback));
        }
    }
}

namespace resource {
    std::shared_ptr<FontAtlasProvider> FontAtlasProvider::instance(
        const std::shared_ptr<foundation::PlatformInterface> &platform,
        const foundation::RenderingInterfacePtr &rendering
    ) {
        return std::make_shared<FontAtlasProviderImpl>(platform, rendering);
    }
}

