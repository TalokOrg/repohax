#include "../../include/haxsdk/core/font.h"
#include "../../include/haxsdk/templates/hashmap.h"
#include "../../include/haxsdk/templates/pair.h"
#include "../../include/haxsdk/templates/ref.h"
#include "../../include/haxsdk/core/texture.h"

#include <dwrite_3.h>
#include <wrl/client.h>
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

constexpr u32 kBitmapSize = 1024;

class WoffLoader : public IDWriteFontFileLoader 
{
public:
    WoffLoader(IDWriteFontFileStream* s) : m_Stream(s)    { m_Stream->AddRef(); }
    ~WoffLoader()                                         { m_Stream->Release(); }

    HRESULT STDMETHODCALLTYPE   CreateStreamFromKey(const void*, u32, IDWriteFontFileStream** stream) override   { *stream = m_Stream; m_Stream->AddRef(); return S_OK; }
    HRESULT STDMETHODCALLTYPE   QueryInterface(REFIID riid, void** ppv) override                                    { if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontFileLoader)) { *ppv = this; return S_OK; } return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE     AddRef() override                                                                   { return ++m_RefCount; }
    ULONG STDMETHODCALLTYPE     Release() override                                                                  { ULONG count = --m_RefCount; if (count == 0) { free(this); return 0; } return count; }

private:
    IDWriteFontFileStream*      m_Stream;
    ULONG                       m_RefCount = 1;
};

struct FontData
{
    IDWriteFontFace* FontFace;
    WoffLoader* WoffLoader;
    HashMap<Pair<u32, u32>, Font::Glyph> Glyphs;
    HashMap<Pair<c16, c16>, f32> Kernings;

    f32 Ascent, Descent, LineHeight, CapHeight;
    f32 DesignUnitsPerEm;
};

struct FontManager
{
    bool Inited = false;
    Vector<FontData*> LoadedFonts{};
    
    struct
    {
        Ref<u8[]> Pixels{};
        HTexture Texture{};
        URect DirtyRect{};
        u32 CurX = 2, CurY = 2, LineH{};
    } Bitmap{};

    IDWriteFactory5* DWriteFactory{};
    IDWriteInMemoryFontFileLoader* DWriteFontFileLoader{};

    f32 Gamma{}, Contrast{};
    u8 GammaLUT[256]{};
};

static FontManager g_Manager;

static HFont LoadWoffFont(Span<const u8> rawData)
{
    HAX_ASSERT(g_Manager.Inited);
    IDWriteFactory5* factory = g_Manager.DWriteFactory;

    DWRITE_CONTAINER_TYPE containerType = factory->AnalyzeContainerType(rawData.Data(), (u32)rawData.Size());
    ComPtr<IDWriteFontFile> pFontFile = nullptr;

    HAX_ASSERT(containerType == DWRITE_CONTAINER_TYPE_WOFF || containerType == DWRITE_CONTAINER_TYPE_WOFF2);
    
    ComPtr<IDWriteFontFileStream> unpackedStream = nullptr;
    HRESULT res = factory->UnpackFontFile(containerType, rawData.Data(), (u32)rawData.Size(), &unpackedStream);
    HAX_ASSERT(SUCCEEDED(res));

    WoffLoader* loader = new WoffLoader(unpackedStream.Get());
    res = factory->RegisterFontFileLoader(loader);
    HAX_ASSERT(SUCCEEDED(res));

    ComPtr<IDWriteFontFile> fontFile = nullptr;
    res = factory->CreateCustomFontFileReference(loader, sizeof(void*), loader, &fontFile);
    HAX_ASSERT(SUCCEEDED(res));
    factory->UnregisterFontFileLoader(loader);

    IDWriteFontFace3* pFontFace = nullptr;
    IDWriteFontFile* files[] = {fontFile.Get()};
    res = factory->CreateFontFace(DWRITE_FONT_FACE_TYPE_TRUETYPE, 1, files, 0, DWRITE_FONT_SIMULATIONS_NONE, (IDWriteFontFace**)&pFontFace);
    HAX_ASSERT(SUCCEEDED(res));

    DWRITE_FONT_METRICS metrics;
    pFontFace->GetMetrics(&metrics);
    const f32 invEm = 1.0f / (f32)metrics.designUnitsPerEm;

    FontData* newFont = new FontData();
    newFont->FontFace = pFontFace;
    newFont->Ascent = metrics.ascent * invEm;
    newFont->Descent = metrics.descent * invEm;
    newFont->CapHeight = metrics.capHeight * invEm;
    newFont->LineHeight = (metrics.ascent + metrics.descent + metrics.lineGap) * invEm;
    newFont->DesignUnitsPerEm =  (f32)metrics.designUnitsPerEm;
    newFont->WoffLoader = loader;

    g_Manager.LoadedFonts.PushBack(newFont);
    return (HFont)(g_Manager.LoadedFonts.Size() - 1);
}

HFont Font::LoadFromMemory(Span<const u8> rawData)
{
    HAX_ASSERT(g_Manager.Inited);
    IDWriteFactory5* factory =  g_Manager.DWriteFactory;
    IDWriteInMemoryFontFileLoader* loader =  g_Manager.DWriteFontFileLoader;

    DWRITE_CONTAINER_TYPE containerType = factory->AnalyzeContainerType(rawData.Data(), (u32)rawData.Size());
    if (containerType == DWRITE_CONTAINER_TYPE_WOFF || containerType == DWRITE_CONTAINER_TYPE_WOFF2)
        return LoadWoffFont(rawData);

    ComPtr<IDWriteFontFile> pFontFile = nullptr;
    HRESULT res = loader->CreateInMemoryFontFileReference(factory, rawData.Data(), (u32)rawData.Size(), nullptr, &pFontFile);
    HAX_ASSERT(SUCCEEDED(res));
    
    IDWriteFontFile* files[] = {pFontFile.Get()};
    IDWriteFontFace* pFontFace = nullptr;
    res = factory->CreateFontFace(DWRITE_FONT_FACE_TYPE_UNKNOWN, 1, files, 0, DWRITE_FONT_SIMULATIONS_NONE, &pFontFace);
    HAX_ASSERT(SUCCEEDED(res));

    DWRITE_FONT_METRICS metrics;
    pFontFace->GetMetrics(&metrics);
    const f32 invEm = 1.0f / (f32)metrics.designUnitsPerEm;

    FontData* newFont = new FontData();
    newFont->FontFace = pFontFace;
    newFont->Ascent = metrics.ascent * invEm;
    newFont->Descent = metrics.descent * invEm;
    newFont->CapHeight = metrics.capHeight * invEm;
    newFont->LineHeight = (metrics.ascent + metrics.descent + metrics.lineGap) * invEm;
    newFont->DesignUnitsPerEm =  (f32)metrics.designUnitsPerEm;

    g_Manager.LoadedFonts.PushBack(newFont);
    return (HFont)( g_Manager.LoadedFonts.Size() - 1);
}

HFont Font::LoadSystem(const c16* family, Weight weight, bool italic)
{
    HAX_ASSERT(g_Manager.Inited);

    IDWriteFactory5* factory =  g_Manager.DWriteFactory;

    IDWriteFontCollection* pCollection = nullptr;
    HRESULT res = factory->GetSystemFontCollection(&pCollection);
    HAX_ASSERT(SUCCEEDED(res));

    u32 index = 0;
    BOOL exists = 0;
    pCollection->FindFamilyName(family, &index, &exists);
    HAX_ASSERT(exists);

    IDWriteFontFamily* pFamily = nullptr;
    pCollection->GetFontFamily(index, &pFamily);

    IDWriteFont* pFont = nullptr;
    pFamily->GetFirstMatchingFont
    (
        (DWRITE_FONT_WEIGHT)weight,
        DWRITE_FONT_STRETCH_NORMAL,
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
        &pFont
    );

    IDWriteFontFace* pFontFace = nullptr;
    pFont->CreateFontFace(&pFontFace);

    DWRITE_FONT_METRICS metrics;
    pFontFace->GetMetrics(&metrics);
    const f32 invEm = 1.0f / (f32)metrics.designUnitsPerEm;

    FontData* newFont = new FontData();
    newFont->FontFace = pFontFace;
    newFont->Ascent = (f32)metrics.ascent * invEm;
    newFont->Descent = (f32)metrics.descent * invEm;
    newFont->LineHeight = (f32)(metrics.ascent + metrics.descent + metrics.lineGap) * invEm;

    pFont->Release();
    pFamily->Release();
    pCollection->Release();

     g_Manager.LoadedFonts.PushBack(newFont);
    return (HFont)( g_Manager.LoadedFonts.Size() - 1);
}

void Font::Unload(HFont hFont)
{
    HAX_ASSERT(g_Manager.Inited);

    if (FontData*& font =  g_Manager.LoadedFonts[(size_t)hFont])
    {
        font->Glyphs.ClearFree();
        font->FontFace->Release();
        if (font->WoffLoader) font->WoffLoader->Release();
        delete font;
        font = nullptr;
    }
}

Font::Metrics Font::GetMetrics(HFont hFont, f32 fontH)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    fontH = Round(fontH);

    return Font::Metrics
    {
        .Ascent = font.Ascent * fontH,
        .CapHeight = font.Ascent * fontH,
        .Descent = font.Descent * fontH,
        .LineHeight = font.LineHeight * fontH
    };
}

f32 Font::GetAscent(HFont hFont, f32 fontH)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    return font.Ascent * fontH;
}

f32 Font::GetDescent(HFont hFont, f32 fontH)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    return font.Descent * fontH;
}

f32 Font::GetCapHeight(HFont hFont, f32 fontH)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    return font.CapHeight * fontH;
}

f32 Font::GetLineHeight(HFont hFont, f32 fontH)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    return font.LineHeight * fontH;
}

class SimpleTextSource : public IDWriteTextAnalysisSource {
    const wchar_t* text;
    u32 length;
public:
    SimpleTextSource(const wchar_t* t, u32 len) : text(t), length(len) {}

    STDMETHODIMP GetTextAtPosition(u32 pos, const wchar_t** textString, u32* textLength) override {
        if (pos >= length) { *textString = nullptr; *textLength = 0; }
        else { *textString = text + pos; *textLength = length - pos; }
        return S_OK;
    }
    STDMETHODIMP GetTextBeforePosition(u32 pos, const wchar_t** textString, u32* textLength) override {
        *textString = nullptr; *textLength = 0; return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override { 
        return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; 
    }
    STDMETHODIMP GetLocaleName(u32 pos, u32* textLength, const wchar_t** localeName) override {
        *textLength = length - pos; *localeName = L"en-US"; return S_OK;
    }
    STDMETHODIMP GetNumberSubstitution(u32 pos, u32* textLength, IDWriteNumberSubstitution** numSub) override {
        *textLength = length - pos; *numSub = nullptr; return S_OK;
    }
    // Стандартный Boilerplate для IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteTextAnalysisSource)) {
            *ppv = this; return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override {
        return 1;
    }
};

static Font::Glyph& FindOrLoadGlyph(FontData& font, u32 sym, u32 size)
{
    Font::Glyph& glyph = font.Glyphs.FindOrAdd({sym, size});
    if (glyph.Baked) return glyph;

    IDWriteFontFace* face = font.FontFace;
    u32 codePoint = sym;
    u16 glyphIndex = 0;
    IDWriteFontFace* fallbackFace = nullptr;

    // Конвертируем UTF-32 (sym) в UTF-16 суррогатную пару для DirectWrite
    wchar_t text[2];
    u32 textLength = 0;
    if (sym <= 0xFFFF) {
        text[0] = (wchar_t)sym;
        textLength = 1;
        // Проверяем индекс в основном шрифте (работает только для BMP)
        face->GetGlyphIndices(&codePoint, 1, &glyphIndex);
    } else {
        text[0] = static_cast<wchar_t>(0xD800 + ((sym - 0x10000) >> 10));
        text[1] = static_cast<wchar_t>(0xDC00 + ((sym - 0x10000) & 0x3FF));
        textLength = 2;
        // Для суррогатных пар GetGlyphIndices от единого codePoint вернет 0
        glyphIndex = 0; 
    }

    // 2. Если символ не найден (glyphIndex == 0), ищем fallback
    if (glyphIndex == 0)
    {
        IDWriteFactory2* factory2 = nullptr;
        if (SUCCEEDED( g_Manager.DWriteFactory->QueryInterface(__uuidof(IDWriteFactory2), (void**)&factory2)))
        {
            IDWriteFontFallback* fontFallback = nullptr;
            if (SUCCEEDED(factory2->GetSystemFontFallback(&fontFallback)))
            {
                SimpleTextSource textSource = SimpleTextSource(text, textLength);
                u32 mappedLength = 0;
                IDWriteFont* mappedFont = nullptr;
                f32 scale = 1.0f;

                HRESULT hr = fontFallback->MapCharacters(
                    &textSource,
                    0, textLength,
                    nullptr,
                    L"Segoe UI",
                    DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_FONT_STRETCH_NORMAL,
                    &mappedLength,
                    &mappedFont,
                    &scale
                );

                if (SUCCEEDED(hr) && mappedFont != nullptr)
                {
                    if (SUCCEEDED(mappedFont->CreateFontFace(&fallbackFace)))
                    {
                        face = fallbackFace;
                        size = (u32)((f32)size * scale);

                        // Получаем правильный индекс из fallback-шрифта
                        if (sym <= 0xFFFF) {
                            face->GetGlyphIndices(&codePoint, 1, &glyphIndex);
                        } else {
                            // Для суррогатных пар используем GetGlyphIndicesW или конвертацию
                            u32 cp[2] = { (u32)text[0], (u32)text[1] };
                            // DirectWrite ожидает массив кодовых точек UTF-32, 
                            // но для суррогатных пар GetGlyphIndices принимает исходный 32-битный sym!
                            face->GetGlyphIndices(&sym, 1, &glyphIndex);
                        }
                    }
                    mappedFont->Release();
                }
                textSource.Release();
                fontFallback->Release();
            }
            factory2->Release();
        }
    }

    DWRITE_GLYPH_RUN run{};
    run.fontFace = face;
    run.fontEmSize = (f32)size;
    run.glyphCount = 1;
    run.glyphIndices = &glyphIndex;

    IDWriteGlyphRunAnalysis* analysis = nullptr;
    IDWriteFactory2* factory2 = nullptr;
     g_Manager.DWriteFactory->QueryInterface(__uuidof(IDWriteFactory2), (void**)&factory2);

    factory2->CreateGlyphRunAnalysis(
        &run,
        nullptr,
        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, // Симметричное сглаживание (плавные округлые буквы)
        DWRITE_MEASURING_MODE_NATURAL,           // Современное естественное позиционирование без привязки к GDI
        DWRITE_GRID_FIT_MODE_ENABLED,            // Оставляем привязку контуров к пикселям, чтобы текст не мылился
        DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,    // Удобный 8-битный растр (1 байт на пиксель)
        0.0f, 0.0f,
        &analysis
    );

    factory2->Release();

    RECT rect;
    analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &rect);

    u32 w = rect.right - rect.left;
    u32 h = rect.bottom - rect.top;
    auto& atlas =  g_Manager.Bitmap;

    if (w > 0 && h > 0)
    {
        if (atlas.CurX + w + 1 >= kBitmapSize) 
        {
            atlas.CurX = 1;
            atlas.CurY += atlas.LineH + 1;
            atlas.LineH = 0;
        }

        u32 bufferSize = w * h;
        u8* alphaBuffer = (u8*)malloc(bufferSize);
        memset(alphaBuffer, 0, bufferSize);

        analysis->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &rect, alphaBuffer, bufferSize);

        for (u32 y = 0; y < h; ++y)
            for (u32 x = 0; x < w; ++x)
                atlas.Pixels[(atlas.CurY + y) * kBitmapSize + (atlas.CurX + x)] =  g_Manager.GammaLUT[alphaBuffer[y * w + x]];
        free(alphaBuffer);

        atlas.DirtyRect.MinX = Min(atlas.DirtyRect.MinX, atlas.CurX);
        atlas.DirtyRect.MinY = Min(atlas.DirtyRect.MinY, atlas.CurY);
        atlas.DirtyRect.MaxX = Max(atlas.DirtyRect.MaxX, atlas.CurX + w);
        atlas.DirtyRect.MaxY = Max(atlas.DirtyRect.MaxY, atlas.CurY + h);
    }

    DWRITE_FONT_METRICS fontMetrics;
    face->GetMetrics(&fontMetrics);
    DWRITE_GLYPH_METRICS glyphMetrics;
    face->GetGdiCompatibleGlyphMetrics
    (
        (f32)size, 
        1.0f,
        nullptr,
        true,
        &glyphIndex, 
        1, 
        &glyphMetrics, 
        false
    );

    f32 scale = (f32)size / (f32)fontMetrics.designUnitsPerEm;

    glyph.W = (int)w;
    glyph.H = (int)h;
    glyph.Advance = Round((f32)glyphMetrics.advanceWidth * scale);
    glyph.OffX = (f32)rect.left;
    glyph.OffY = Round((font.Ascent * (f32)size)) + (f32)rect.top;

    f32 invSize = 1.0f / (f32)kBitmapSize;
    glyph.UV0 = { (atlas.CurX + 0.5f) * invSize, (atlas.CurY + 0.5f) * invSize };
    glyph.UV1 = { (atlas.CurX + w - 0.5f) * invSize, (atlas.CurY + h - 0.5f) * invSize };

    atlas.CurX += w + 1;
    atlas.LineH = Max(atlas.LineH, h);
    glyph.Baked = true;

    analysis->Release();
    return glyph;
}

static Font::Glyph& FindOrLoadGlyph(FontData& font, u32 sym, f32 fSize)
{
    fSize = Round(fSize);
    return FindOrLoadGlyph(font, sym, (u32)fSize);
}

static f32 GetKerning(FontData& font, c16 sym1, c16 sym2)
{
    f32* kerning = font.Kernings.Get({sym1, sym2});
    if (kerning != nullptr)
        return *kerning;

    IDWriteFontFace1* face1 = nullptr;
    font.FontFace->QueryInterface(__uuidof(IDWriteFontFace1), (void**)&face1);

    u16 glyphIndices[2];
    u32 codePoints[2] = {(u32)sym1, (u32)sym2};
    font.FontFace->GetGlyphIndices(codePoints, 2, glyphIndices);

    int adjustment = 0;
    face1->GetKerningPairAdjustments(1, glyphIndices, &adjustment);

    face1->Release();

    f32 k = (f32)adjustment * (1.f / font.DesignUnitsPerEm);
    font.Kernings.Insert({sym1, sym2}, k);
    return k;
}

Vector2 Font::CalcTextSize(HFont hFont, WStringView text, f32 size, f32 spacing)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    size = Round(size);

    Vector2 textSize = {0.f, Round(font.LineHeight * size)};
    f32 curLineWidth = 0.f;

    size_t len = text.Length();
    for (size_t i = 0; i < len; ++i)
    {
        c16 wc = text[i];

        if (wc == '\n')
        {
            textSize.X = Max(textSize.X, curLineWidth);
            textSize.Y += font.LineHeight * size;
            curLineWidth = 0.f;
            continue;
        }

        const Glyph& glyph = FindOrLoadGlyph(font, wc, (u32)size);

        if (i + 1 == len)
        {
            curLineWidth += glyph.OffX + (f32)glyph.W;
        }
        else
        {
            curLineWidth += glyph.Advance * spacing;
        }
    }

    textSize.X = Max(textSize.X, curLineWidth);
    return textSize;
}

Vector2 Font::GetGlyphSize(HFont hFont, c16 sym, f32 h)
{
     HAX_ASSERT(g_Manager.Inited);

    FontData& font = * g_Manager.LoadedFonts[(size_t)hFont];
    h = Round(h);

    const Glyph& glyph = FindOrLoadGlyph(font, (u32)sym, (u32)h);
    return Vector2((f32)glyph.W, (f32)glyph.H);
}

void Font::BakeRange(HFont hFont, c16 from, c16 to, u32 size)
{
    HAX_ASSERT(g_Manager.Inited);

    FontData& font = *g_Manager.LoadedFonts[(size_t)hFont];

    for (c16 sym = from; sym < to; ++sym)
        FindOrLoadGlyph(font, sym, size);
}

static void GenerateGammaLUT(uint8_t* table, f32 gamma, f32 contrast)
{
    for (int i = 0; i < 256; ++i) 
        table[i] = (u8)Clamp(255.f * std::pow(((f32)i / 255.f), gamma), 0.f, 255.f);
}

void Font::Internal::Init()
{
    g_Manager.Inited = true;

    HRESULT res = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), (IUnknown**)& g_Manager.DWriteFactory);
    HAX_ASSERT(SUCCEEDED(res));

    {
        IDWriteRenderingParams* params = nullptr;
        res =  g_Manager.DWriteFactory->CreateRenderingParams(&params);
        HAX_ASSERT(SUCCEEDED(res));

        //ctx.Gamma = params->GetGamma();
        //ctx.Contrast = params->GetEnhancedContrast();
        g_Manager.Gamma = 1.0f;

        GenerateGammaLUT( g_Manager.GammaLUT,  g_Manager.Gamma,  g_Manager.Contrast);

        params->Release();
    }

    g_Manager.LoadedFonts.Resize(1);

    res =  g_Manager.DWriteFactory->CreateInMemoryFontFileLoader(& g_Manager.DWriteFontFileLoader);
    HAX_ASSERT(SUCCEEDED(res));

    res =  g_Manager.DWriteFactory->RegisterFontFileLoader( g_Manager.DWriteFontFileLoader);
    HAX_ASSERT(SUCCEEDED(res));

    g_Manager.Bitmap.Pixels = Ref<u8[]>(new u8[(usize)kBitmapSize * kBitmapSize]());
    g_Manager.Bitmap.DirtyRect.MinX = g_Manager.Bitmap.DirtyRect.MinY = (u32)-1;
    g_Manager.Bitmap.Texture = Texture::Create(g_Manager.Bitmap.Pixels, kBitmapSize, kBitmapSize, Texture::Format::R8_UNorm);
}

void Font::Internal::Shutdown()
{
    for (usize i = 1; i <  g_Manager.LoadedFonts.Size(); ++i) 
        Font::Unload((HFont)i);

    Texture::Destroy( g_Manager.Bitmap.Texture);

    g_Manager.DWriteFactory->UnregisterFontFileLoader(g_Manager.DWriteFontFileLoader);
    g_Manager.DWriteFontFileLoader->Release();
    g_Manager.DWriteFactory->Release();

    g_Manager = {};
}

void Font::Internal::SendFontAtlas()
{
    if (!g_Manager.Bitmap.DirtyRect.IsInverted())
    {
        auto& bitmap = g_Manager.Bitmap;
        Texture::Update(bitmap.Texture, bitmap.DirtyRect, bitmap.Pixels);
        //g_Context->AtlasUpdFrame = g_Context->TotalFrames;

        bitmap.DirtyRect.MinX =  bitmap.DirtyRect.MinY = (u32)-1;
        bitmap.DirtyRect.MaxX =  bitmap.DirtyRect.MaxY = 0;
    }
}

const Font::Glyph& Font::Internal::GetGlyph(HFont font, u32 sym, u32 size)
{
    return FindOrLoadGlyph(*g_Manager.LoadedFonts[(usize)font], sym, size);
}
