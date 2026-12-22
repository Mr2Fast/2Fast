#include "rasterizer.hpp"
#include "fonts.hpp"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <iterator>
#include <new>
#include <span>

namespace fast::ui {

namespace {

constexpr const wchar_t* family_prefixes[] = {L"Chakra Petch", L"Inter", L"Pricedown"};

struct Style {
    unsigned family;
    DWRITE_FONT_WEIGHT weight;
    float tracking;
};

constexpr Style styles[] = {
    {0, DWRITE_FONT_WEIGHT_BOLD, 0.02f},
    {1, DWRITE_FONT_WEIGHT_MEDIUM, 0.f},
    {1, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0.f},
    {1, DWRITE_FONT_WEIGHT_NORMAL, 0.f},
    {2, DWRITE_FONT_WEIGHT_BOLD, 0.f},
};

constexpr std::size_t format_limit = 64;

unsigned slot(Face face) noexcept
{
    return static_cast<unsigned>(face);
}

}

std::unique_ptr<Rasterizer> Rasterizer::create() noexcept
{
    std::unique_ptr<Rasterizer> rasterizer(new (std::nothrow) Rasterizer);
    if (!rasterizer ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory5),
                                   reinterpret_cast<IUnknown**>(rasterizer->factory.GetAddressOf()))) ||
        !rasterizer->load_fonts() || !rasterizer->prepare_target())
        return nullptr;
    return rasterizer;
}

Rasterizer::~Rasterizer()
{
    formats.clear();
    fonts.Reset();
    if (registered)
        factory->UnregisterFontFileLoader(loader.Get());
    if (dc) {
        if (original)
            SelectObject(dc, original);
        DeleteDC(dc);
    }
    if (bitmap)
        DeleteObject(bitmap);
}

bool Rasterizer::load_fonts() noexcept
{
    if (FAILED(factory->CreateInMemoryFontFileLoader(loader.GetAddressOf())) ||
        FAILED(factory->RegisterFontFileLoader(loader.Get())))
        return false;
    registered = true;

    Com<IDWriteFontSetBuilder1> builder;
    if (FAILED(factory->CreateFontSetBuilder(builder.GetAddressOf())))
        return false;
    const std::span<const unsigned char> sources[] = {fonts::display, fonts::body, fonts::wordmark};
    for (std::size_t index = 0; index < std::size(sources); ++index) {
        const auto& source = sources[index];
        UINT64 size = source.size();
        const void* data = source.data();
        if (index < 2) {
            // Chakra Petch and Inter ship as WOFF2; Pricedown ships as a raw TTF.
            Com<IDWriteFontFileStream> stream;
            const void* unpacked = nullptr;
            void* context = nullptr;
            if (FAILED(factory->UnpackFontFile(DWRITE_CONTAINER_TYPE_WOFF2, source.data(),
                                               static_cast<UINT32>(source.size()), stream.GetAddressOf())) ||
                FAILED(stream->GetFileSize(&size)) || size > UINT32_MAX ||
                FAILED(stream->ReadFileFragment(&unpacked, 0, size, &context)))
                return false;
            data = unpacked;
            Com<IDWriteFontFile> file;
            const HRESULT created = loader->CreateInMemoryFontFileReference(
                factory.Get(), data, static_cast<UINT32>(size), nullptr, file.GetAddressOf());
            stream->ReleaseFileFragment(context);
            if (FAILED(created) || FAILED(builder->AddFontFile(file.Get())))
                return false;
            continue;
        }
        Com<IDWriteFontFile> file;
        const HRESULT created = loader->CreateInMemoryFontFileReference(
            factory.Get(), data, static_cast<UINT32>(size), nullptr, file.GetAddressOf());
        if (FAILED(created) || FAILED(builder->AddFontFile(file.Get())))
            return false;
    }

    Com<IDWriteFontSet> set;
    if (FAILED(builder->CreateFontSet(set.GetAddressOf())) ||
        FAILED(factory->CreateFontCollectionFromFontSet(set.Get(), fonts.GetAddressOf())) || !name_families())
        return false;

    for (unsigned i = 0; i < std::size(styles); ++i) {
        UINT32 index = 0;
        BOOL exists = FALSE;
        Com<IDWriteFontFamily1> family;
        Com<IDWriteFont> font;
        if (FAILED(fonts->FindFamilyName(families[styles[i].family], &index, &exists)) || !exists ||
            FAILED(fonts->GetFontFamily(index, family.GetAddressOf())) ||
            FAILED(family->GetFirstMatchingFont(styles[i].weight, DWRITE_FONT_STRETCH_NORMAL,
                                                DWRITE_FONT_STYLE_NORMAL, font.GetAddressOf())))
            return false;
        DWRITE_FONT_METRICS metrics{};
        font->GetMetrics(&metrics);
        if (!metrics.designUnitsPerEm)
            return false;
        cap_heights[i] = static_cast<float>(metrics.capHeight) / metrics.designUnitsPerEm;
    }
    return true;
}

bool Rasterizer::name_families() noexcept
{
    for (UINT32 i = 0; i < fonts->GetFontFamilyCount(); ++i) {
        Com<IDWriteFontFamily1> family;
        Com<IDWriteLocalizedStrings> names;
        wchar_t name[64]{};
        if (FAILED(fonts->GetFontFamily(i, family.GetAddressOf())) ||
            FAILED(family->GetFamilyNames(names.GetAddressOf())) ||
            FAILED(names->GetString(0, name, static_cast<UINT32>(std::size(name)))))
            continue;
        for (unsigned f = 0; f < std::size(family_prefixes); ++f)
            if (!families[f][0] && std::wcsncmp(name, family_prefixes[f], std::wcslen(family_prefixes[f])) == 0)
                wcscpy_s(families[f], std::size(families[f]), name);
    }
    return families[0][0] && families[1][0] && families[2][0];
}

bool Rasterizer::prepare_target() noexcept
{
    const auto properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        96.f, 96.f);
    Com<IDWriteRenderingParams> params;
    IDWriteFactory* const base = factory.Get();
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf())) ||
        FAILED(d2d->CreateDCRenderTarget(&properties, target.GetAddressOf())) ||
        FAILED(target->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f), brush.GetAddressOf())) ||
        FAILED(base->CreateCustomRenderingParams(1.8f, 0.5f, 0.f, DWRITE_PIXEL_GEOMETRY_FLAT,
                                                 DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, params.GetAddressOf())))
        return false;
    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    target->SetTextRenderingParams(params.Get());
    dc = CreateCompatibleDC(nullptr);
    return dc != nullptr;
}

bool Rasterizer::reserve(std::uint32_t width, std::uint32_t height) noexcept
{
    if (width <= capacity_width && height <= capacity_height)
        return true;
    const auto round_up = [](std::uint32_t value) { return (value + 63u) & ~63u; };
    const std::uint32_t grown_width = round_up(std::max(width, capacity_width));
    const std::uint32_t grown_height = round_up(std::max(height, capacity_height));

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = static_cast<LONG>(grown_width);
    info.bmiHeader.biHeight = -static_cast<LONG>(grown_height);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    const HBITMAP created = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!created)
        return false;
    const HGDIOBJ previous = SelectObject(dc, created);
    if (!original)
        original = previous;
    if (bitmap)
        DeleteObject(bitmap);
    bitmap = created;
    bits = pixels;
    capacity_width = grown_width;
    capacity_height = grown_height;
    return true;
}

IDWriteTextFormat* Rasterizer::format(Face face, int size) noexcept
{
    for (const auto& entry : formats)
        if (entry.face == face && entry.size == size)
            return entry.format.Get();

    const auto& style = styles[slot(face)];
    Com<IDWriteTextFormat> created;
    if (FAILED(factory->CreateTextFormat(families[style.family], fonts.Get(), style.weight, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(size), L"en-us",
                                         created.GetAddressOf())))
        return nullptr;
    created->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    try {
        if (formats.size() >= format_limit)
            formats.clear();
        formats.push_back({face, size, created});
    } catch (...) {
        return nullptr;
    }
    return formats.back().format.Get();
}

bool Rasterizer::render(std::string_view text, Face face, int size, Glyphs& glyphs) noexcept
{
    wchar_t wide[256];
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide,
                                           static_cast<int>(std::size(wide)));
    IDWriteTextFormat* const text_format = length > 0 ? format(face, size) : nullptr;
    Com<IDWriteTextLayout> layout;
    if (!text_format || FAILED(factory->CreateTextLayout(wide, static_cast<UINT32>(length), text_format, 4096.f,
                                                         1024.f, layout.GetAddressOf())))
        return false;

    const auto& style = styles[slot(face)];
    Com<IDWriteTextLayout1> spaced;
    if (style.tracking > 0 && SUCCEEDED(layout.As(&spaced)))
        spaced->SetCharacterSpacing(0.f, style.tracking * size, 0.f, {0, static_cast<UINT32>(length)});

    DWRITE_TEXT_METRICS metrics{};
    DWRITE_LINE_METRICS line{};
    UINT32 lines = 0;
    if (FAILED(layout->GetMetrics(&metrics)) || FAILED(layout->GetLineMetrics(&line, 1, &lines)) || lines != 1)
        return false;

    const auto pad = static_cast<std::uint32_t>(std::ceil(size * 0.25f));
    const auto width = static_cast<std::uint32_t>(std::ceil(metrics.widthIncludingTrailingWhitespace)) + 2 * pad;
    const auto height = static_cast<std::uint32_t>(std::ceil(metrics.height)) + 2;
    if (width > 2048 || height > 512 || !reserve(width, height))
        return false;

    const RECT area{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    if (FAILED(target->BindDC(dc, &area)))
        return false;
    target->BeginDraw();
    target->Clear(D2D1::ColorF(0.f, 0.f, 0.f));
    target->DrawTextLayout(D2D1::Point2F(static_cast<float>(pad), 1.f), layout.Get(), brush.Get());
    if (FAILED(target->EndDraw()))
        return false;
    GdiFlush();

    try {
        glyphs.pixels.resize(static_cast<std::size_t>(width) * height * 4);
    } catch (...) {
        return false;
    }
    const auto* source = static_cast<const std::uint8_t*>(bits);
    for (std::uint32_t y = 0; y < height; ++y) {
        const auto* row = source + static_cast<std::size_t>(y) * capacity_width * 4;
        auto* out = glyphs.pixels.data() + static_cast<std::size_t>(y) * width * 4;
        for (std::uint32_t x = 0; x < width; ++x) {
            out[x * 4] = out[x * 4 + 1] = out[x * 4 + 2] = 255;
            out[x * 4 + 3] = row[x * 4 + 1];
        }
    }
    glyphs.width = width;
    glyphs.height = height;
    glyphs.left = static_cast<float>(pad);
    glyphs.middle = 1.f + line.baseline - cap_heights[slot(face)] * size / 2;
    glyphs.advance = metrics.width;
    return true;
}

}
