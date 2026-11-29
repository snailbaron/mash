#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>

namespace {

constexpr int defaultRate = 44100;
constexpr int defaultChannels = 2;
constexpr double defaultVolume = 0.7;

struct Data {
    pw_main_loop* loop = nullptr;
    pw_stream* stream = nullptr;
    double accumulator = 0.0;
};

void onProcess(void* userdata)
{
    auto* data = static_cast<Data*>(userdata);

    auto* b = pw_stream_dequeue_buffer(data->stream);
    if (b == nullptr) {
        pw_log_warn("out of buffers: %m");
        return;
    }

    auto* buf = b->buffer;
    auto* dst = static_cast<int16_t*>(buf->datas[0].data);
    if (dst == nullptr) {
        return;
    }

    auto stride = sizeof(int16_t) * defaultChannels;
    auto nFrames = buf->datas[0].maxsize / stride;
    if (b->requested > 0) {
        nFrames = std::min(nFrames, b->requested);
    }

    for (auto i = 0ull; i < nFrames; i++) {
        data->accumulator = std::remainder(
            data->accumulator + (2 * M_PI * 440 / defaultRate), 2 * M_PI);

        auto val = static_cast<int16_t>(
            std::sin(data->accumulator) * defaultVolume * 32767.0);
        for (int c = 0; c < defaultChannels; c++) {
            *dst++ = val;
        }
    }

    buf->datas[0].chunk->offset = 0;
    buf->datas[0].chunk->stride = static_cast<int32_t>(stride);
    buf->datas[0].chunk->size = nFrames * stride;

    pw_stream_queue_buffer(data->stream, b);
}

} // namespace

int main(int argc, char* argv[])
{
    pw_init(&argc, &argv);

    std::cout << "headers version: " << pw_get_headers_version() << "\n";
    std::cout << "library version: " << pw_get_library_version() << "\n";

    auto data = Data{};

    data.loop = pw_main_loop_new(nullptr /*props*/);

    auto streamEvents = pw_stream_events{
        .version = PW_VERSION_STREAM_EVENTS,
        .process = onProcess,
    };
    data.stream = pw_stream_new_simple(
        pw_main_loop_get_loop(data.loop),
        "audio-src",
        pw_properties_new(
            PW_KEY_MEDIA_TYPE,
            "Audio",
            PW_KEY_MEDIA_CATEGORY,
            "Playback",
            PW_KEY_MEDIA_ROLE,
            "Music",
            nullptr),
        &streamEvents,
        &data);

    auto buffer = std::array<uint8_t, 1024>{};
    auto b = SPA_POD_BUILDER_INIT(buffer.data(), buffer.size());

    auto audioInfoRaw = SPA_AUDIO_INFO_RAW_INIT(
            .format = SPA_AUDIO_FORMAT_S16,
            .rate = defaultRate,
            .channels = defaultChannels);
    const auto* params =
        spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &audioInfoRaw);

    pw_stream_connect(
        data.stream,
        PW_DIRECTION_OUTPUT,
        PW_ID_ANY,
        pw_stream_flags(
            PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS |
            PW_STREAM_FLAG_RT_PROCESS),
        &params,
        1);

    pw_main_loop_run(data.loop);

    pw_stream_destroy(data.stream);
    pw_main_loop_destroy(data.loop);
}
