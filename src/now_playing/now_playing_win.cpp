




#ifdef _WIN32
#include "now_playing.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <inspectable.h>
#include <roapi.h>
#include <winstring.h>
#include <shcore.h>
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <thread>




namespace onyx::now_playing::winrt {

constexpr GUID statics_iid{0x2050c4ee, 0x11a0, 0x57de, {0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45}};

constexpr GUID async_info_iid{0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

struct AsyncInfo : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Id(UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Status(INT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ErrorCode(HRESULT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE Cancel() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};

template <class T> struct AsyncOperation : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(T**) = 0;
};
struct MediaProperties : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Subtitle(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTitle(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TrackNumber(INT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Genres(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTrackCount(INT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackType(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Thumbnail(IInspectable**) = 0;
};
struct TimelineProperties : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_EndTime(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Position(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_LastUpdatedTime(INT64*) = 0;
};
struct PlaybackInfo : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Controls(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(INT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackType(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AutoRepeatMode(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackRate(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsShuffleActive(IUnknown**) = 0;
};
struct Session : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_SourceAppUserModelId(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryGetMediaPropertiesAsync(AsyncOperation<MediaProperties>**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTimelineProperties(TimelineProperties**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPlaybackInfo(PlaybackInfo**) = 0;
};
struct Manager : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSession(Session**) = 0;
};
struct ManagerStatics : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RequestAsync(AsyncOperation<Manager>**) = 0;
};
struct StreamReference : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE OpenReadAsync(AsyncOperation<IInspectable>**) = 0;
};

}

namespace onyx::now_playing::detail {
namespace {
using namespace winrt;

template <class T> class Ref {
    T* p_{};
public:
    Ref() = default;
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    ~Ref() { reset(); }
    void reset() { if (p_) p_->Release(); p_ = nullptr; }
    T** put() { reset(); return &p_; }
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
};

class String {
    HSTRING s_{};
public:
    ~String() { if (s_) WindowsDeleteString(s_); }
    HSTRING* put() { return &s_; }
    std::string utf8() const {
        UINT32 length = 0;
        const wchar_t* raw = s_ ? WindowsGetStringRawBuffer(s_, &length) : nullptr;
        if (!raw || !length) return {};
        const int size = WideCharToMultiByte(CP_UTF8, 0, raw, int(length), nullptr, 0, nullptr, nullptr);
        std::string out(size_t(std::max(0, size)), '\0');
        if (size > 0) WideCharToMultiByte(CP_UTF8, 0, raw, int(length), out.data(), size, nullptr, nullptr);
        return out;
    }
};



template <class T> bool await(AsyncOperation<T>* operation, T** result, Sink& sink, int timeout_ms = 3000) {
    if (!operation) return false;
    Ref<AsyncInfo> info;
    if (FAILED(operation->QueryInterface(async_info_iid, reinterpret_cast<void**>(info.put())))) return false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    INT32 status = 0;
    while (SUCCEEDED(info->get_Status(&status)) && status == 0) {
        if (sink.cancelled() || std::chrono::steady_clock::now() > deadline) { info->Cancel(); return false; }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return status == 1 && SUCCEEDED(operation->GetResults(result)) && *result;
}



std::vector<uint8_t> decode_cover(IInspectable* reference, IWICImagingFactory* wic, Sink& sink) {
    std::vector<uint8_t> out;
    Ref<StreamReference> source;

    constexpr GUID reference_iid{0x33ee3134, 0x1dd6, 0x4e3a, {0x80, 0x67, 0xd1, 0xc1, 0x62, 0xe8, 0x64, 0x2b}};
    if (!reference || !wic || FAILED(reference->QueryInterface(reference_iid, reinterpret_cast<void**>(source.put()))))
        return out;
    Ref<AsyncOperation<IInspectable>> opening;
    Ref<IInspectable> stream;
    if (FAILED(source->OpenReadAsync(opening.put())) || !await(opening.get(), stream.put(), sink)) return out;
    Ref<IStream> classic;
    if (FAILED(CreateStreamOverRandomAccessStream(stream.get(), IID_IStream, reinterpret_cast<void**>(classic.put()))))
        return out;
    Ref<IWICBitmapDecoder> decoder;
    Ref<IWICBitmapFrameDecode> frame;
    if (FAILED(wic->CreateDecoderFromStream(classic.get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.put()))
        || FAILED(decoder->GetFrame(0, frame.put()))) return out;
    UINT width = 0, height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || !width || !height) return out;
    const UINT side = std::min(width, height);
    Ref<IWICBitmapClipper> clipper;
    const WICRect crop{INT((width - side) / 2), INT((height - side) / 2), INT(side), INT(side)};
    if (FAILED(wic->CreateBitmapClipper(clipper.put())) || FAILED(clipper->Initialize(frame.get(), &crop))) return out;
    Ref<IWICBitmapScaler> scaler;
    if (FAILED(wic->CreateBitmapScaler(scaler.put()))
        || FAILED(scaler->Initialize(clipper.get(), art_size, art_size, WICBitmapInterpolationModeFant)))
        return out;
    Ref<IWICFormatConverter> converter;
    if (FAILED(wic->CreateFormatConverter(converter.put()))
        || FAILED(converter->Initialize(scaler.get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                        nullptr, 0, WICBitmapPaletteTypeCustom))) return out;
    out.resize(size_t(art_size) * art_size * 4);
    if (FAILED(converter->CopyPixels(nullptr, art_size * 4, UINT(out.size()), out.data()))) out.clear();
    return out;
}

INT64 now_filetime() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return INT64(ULARGE_INTEGER{{ft.dwLowDateTime, ft.dwHighDateTime}}.QuadPart);
}

struct Apartment {
    bool ro{}, com{};
    Apartment() {
        ro = SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED));
        com = !ro && SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    }
    ~Apartment() { if (ro) RoUninitialize(); else if (com) CoUninitialize(); }
};
}

void run(Sink& sink) {
    Apartment apartment;
    HSTRING_HEADER header{};
    HSTRING name{};
    static constexpr wchar_t class_name[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
    if (FAILED(WindowsCreateStringReference(class_name, UINT32(std::size(class_name) - 1), &header, &name)))
        throw std::runtime_error("unable to name the session manager");
    Ref<ManagerStatics> statics;
    if (FAILED(RoGetActivationFactory(name, statics_iid, reinterpret_cast<void**>(statics.put()))))
        throw std::runtime_error("media session manager unavailable (Windows 10 1809+ required)");
    Ref<AsyncOperation<Manager>> request;
    Ref<Manager> manager;
    if (FAILED(statics->RequestAsync(request.put())) || !await(request.get(), manager.put(), sink, 10000))
        throw std::runtime_error("media session manager request failed");
    Ref<IWICImagingFactory> wic;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory,
                     reinterpret_cast<void**>(wic.put()));




    std::string shown_key, pending_key;
    int attempts = 0;
    while (!sink.cancelled() && sink.wanted()) {
        Track track;
        Ref<Session> session;
        if (SUCCEEDED(manager->GetCurrentSession(session.put())) && session) {
            track.present = true;
            Ref<PlaybackInfo> playback;
            INT32 status = 0;
            if (SUCCEEDED(session->GetPlaybackInfo(playback.put())) && playback) playback->get_PlaybackStatus(&status);
            track.playing = status == 4;
            Ref<TimelineProperties> timeline;
            if (SUCCEEDED(session->GetTimelineProperties(timeline.put())) && timeline) {
                INT64 start = 0, end = 0, position = 0, updated = 0;
                timeline->get_StartTime(&start);
                timeline->get_EndTime(&end);
                timeline->get_Position(&position);
                timeline->get_LastUpdatedTime(&updated);
                track.duration = double(std::max<INT64>(0, end - start)) / 1e7;
                track.position = double(std::max<INT64>(0, position - start)) / 1e7;


                const double behind = updated > 0 ? double(now_filetime() - updated) / 1e7 : 0;
                if (track.playing && behind > 0 && behind < 24 * 3600) track.position += behind;
                if (track.duration > 0) track.position = std::min(track.position, track.duration);
            }
            track.stamp = clock();
            Ref<AsyncOperation<MediaProperties>> fetching;
            Ref<MediaProperties> properties;
            if (SUCCEEDED(session->TryGetMediaPropertiesAsync(fetching.put())) && await(fetching.get(), properties.put(), sink)) {
                String title, artist;
                properties->get_Title(title.put());
                properties->get_Artist(artist.put());
                track.title = title.utf8();
                track.artist = artist.utf8();
                const std::string key = track.title + '\n' + track.artist;
                if (key != pending_key) { pending_key = key; attempts = 0; }
                if (key != shown_key && attempts < 4) {
                    ++attempts;
                    Ref<IInspectable> thumbnail;
                    std::vector<uint8_t> art;
                    if (SUCCEEDED(properties->get_Thumbnail(thumbnail.put())) && thumbnail)
                        art = decode_cover(thumbnail.get(), wic.get(), sink);
                    if (!art.empty() || attempts == 1 || attempts == 4) {


                        if (!art.empty() || attempts == 4) shown_key = key;
                        sink.publish(track, true, std::move(art));
                    } else {
                        sink.publish(track, false, {});
                    }
                } else {
                    sink.publish(track, false, {});
                }
            } else {
                sink.publish(track, false, {});
            }
        } else {
            if (!shown_key.empty() || !pending_key.empty()) sink.publish(track, true, {});
            else sink.publish(track, false, {});
            shown_key.clear();
            pending_key.clear();
            attempts = 0;
        }
        sink.wait(500);
    }
}
}
#endif
