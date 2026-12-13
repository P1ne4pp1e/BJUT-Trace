#include "Photo.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <fstream>

using namespace std;
using Microsoft::WRL::ComPtr;
namespace trace {
namespace {
void checkImage(HRESULT result) {
    require(SUCCEEDED(result), L"图片损坏或无法处理，请选择 JPG、PNG 或 BMP 图片");
}
struct Imaging {
    HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> factory;
    Imaging() {
        if (FAILED(init) && init != RPC_E_CHANGED_MODE) throw runtime_error("COM initialization failed");
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&factory)))) {
            if (SUCCEEDED(init)) CoUninitialize();
            throw runtime_error("Windows Imaging Component unavailable");
        }
    }
    ~Imaging() {
        factory.Reset();
        if (SUCCEEDED(init)) CoUninitialize();
    }
};

WICBitmapTransformOptions rotation(IWICBitmapFrameDecode* frame) {
    ComPtr<IWICMetadataQueryReader> metadata;
    if (FAILED(frame->GetMetadataQueryReader(&metadata))) return WICBitmapTransformRotate0;
    PROPVARIANT orientation{};
    if (FAILED(metadata->GetMetadataByName(L"/app1/ifd/{ushort=274}", &orientation)))
        return WICBitmapTransformRotate0;
    auto code = orientation.vt == VT_UI2 ? orientation.uiVal : 1;
    PropVariantClear(&orientation);
    switch (code) {
    case 2: return WICBitmapTransformFlipHorizontal;
    case 3: return WICBitmapTransformRotate180;
    case 4: return WICBitmapTransformFlipVertical;
    case 5: return WICBitmapTransformOptions(WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal);
    case 6: return WICBitmapTransformRotate90;
    case 7: return WICBitmapTransformOptions(WICBitmapTransformRotate90 | WICBitmapTransformFlipVertical);
    case 8: return WICBitmapTransformRotate270;
    default: return WICBitmapTransformRotate0;
    }
}
} // namespace

Bytes loadImageFile(const filesystem::path& path) {
    ifstream file(path, ios::binary | ios::ate);
    require(bool(file), L"无法读取照片，请检查文件位置");
    auto length = file.tellg();
    require(length > 0 && length <= streamoff(maxImageBytes), L"图片应小于 12 MB");
    Bytes data(static_cast<size_t>(length));
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(data.data()), length)), L"照片读取不完整");
    return data;
}

PhotoPixels decodeImage(const Bytes& data, int maxSide) {
    require(!data.empty() && data.size() <= maxImageBytes && maxSide > 0 && maxSide <= 1600,
            L"照片大小超出限制");
    Imaging wic;
    ComPtr<IWICStream> input;
    checkImage(wic.factory->CreateStream(&input));
    checkImage(input->InitializeFromMemory(const_cast<BYTE*>(data.data()), DWORD(data.size())));
    ComPtr<IWICBitmapDecoder> decoder;
    checkImage(
        wic.factory->CreateDecoderFromStream(input.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder));
    GUID container{};
    checkImage(decoder->GetContainerFormat(&container));
    require(container == GUID_ContainerFormatJpeg || container == GUID_ContainerFormatBmp ||
                container == GUID_ContainerFormatPng,
            L"只支持 JPG、PNG 或 BMP 图片");
    ComPtr<IWICBitmapFrameDecode> frame;
    checkImage(decoder->GetFrame(0, &frame));
    unsigned w = 0, h = 0;
    checkImage(frame->GetSize(&w, &h));
    require(w > 0 && h > 0 && w <= 16384 && h <= 16384 && uint64_t(w) * h <= 48000000,
            L"照片分辨率过高，请先缩小");
    ComPtr<IWICBitmapSource> source = frame;
    // 解码时就缩小到显示尺寸，再转向、合成透明背景，避免创建整张原图副本。
    if (max(w, h) > unsigned(maxSide)) {
        unsigned side = max(w, h);
        w = max(1u, w * maxSide / side);
        h = max(1u, h * maxSide / side);
        ComPtr<IWICBitmapScaler> scale;
        checkImage(wic.factory->CreateBitmapScaler(&scale));
        checkImage(scale->Initialize(source.Get(), w, h, WICBitmapInterpolationModeFant));
        source = scale;
    }
    auto direction = rotation(frame.Get());
    if (direction != WICBitmapTransformRotate0) {
        ComPtr<IWICBitmapFlipRotator> rotate;
        checkImage(wic.factory->CreateBitmapFlipRotator(&rotate));
        checkImage(rotate->Initialize(source.Get(), direction));
        source = rotate;
        checkImage(source->GetSize(&w, &h));
    }
    ComPtr<IWICBitmapSource> bgra;
    checkImage(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, source.Get(), &bgra));
    PhotoPixels out{int(w), int(h), Bytes(w * h * 4)};
    checkImage(bgra->CopyPixels(nullptr, w * 4, UINT(out.pixels.size()), out.pixels.data()));
    return out;
}

Bytes normalizePhoto(const Bytes& original) {
    auto img = decodeImage(original, 1280);
    Imaging wic;
    ComPtr<IStream> stream;
    checkImage(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
    ComPtr<IWICBitmapEncoder> encoder;
    checkImage(wic.factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder));
    checkImage(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> props;
    checkImage(encoder->CreateNewFrame(&frame, &props));
    PROPBAG2 option{};
    option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
    VARIANT quality{};
    quality.vt = VT_R4;
    quality.fltVal = .85f;
    checkImage(props->Write(1, &option, &quality));
    checkImage(frame->Initialize(props.Get()));
    checkImage(frame->SetSize(img.width, img.height));
    auto format = GUID_WICPixelFormat24bppBGR;
    checkImage(frame->SetPixelFormat(&format));
    require(format == GUID_WICPixelFormat24bppBGR, L"JPEG 编码不可用");
    // 重新编码像素，不复制照片中的 GPS、相机信息和原路径。
    Bytes bgr(size_t(img.width) * img.height * 3);
    for (size_t i = 0, j = 0; i < img.pixels.size(); i += 4, j += 3) {
        int alpha = img.pixels[i + 3];
        for (int channel = 0; channel < 3; ++channel)
            bgr[j + channel] = uint8_t((img.pixels[i + channel] * alpha + 255 * (255 - alpha)) / 255);
    }
    checkImage(frame->WritePixels(img.height, img.width * 3, UINT(bgr.size()), bgr.data()));
    checkImage(frame->Commit());
    checkImage(encoder->Commit());
    STATSTG info{};
    checkImage(stream->Stat(&info, STATFLAG_NONAME));
    require(info.cbSize.QuadPart > 0 && info.cbSize.QuadPart <= 3 * 1024 * 1024, L"压缩后的照片过大");
    Bytes encoded(info.cbSize.LowPart);
    checkImage(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    ULONG count = 0;
    checkImage(stream->Read(encoded.data(), ULONG(encoded.size()), &count));
    require(count == encoded.size(), L"照片编码不完整");
    return encoded;
}
} // namespace trace
