#include "newmod.h"

#include "base/v1/envelope.pb.h"
#include "ws.h"
#include <cstdint>

using base::v1::Envelope;

namespace
{

uint64_t now_ms()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace

newmod_t::newmod_t()
{
    WSS.on(Envelope::kReadAudioReq, [this](auto &c) { read_audio_req(c); });
}

void newmod_t::read_audio_req(const Envelope &packet)
{
    auto now = now_ms();
    Envelope rep_p;
    auto &rep = *rep_p.mutable_read_audio_rep();

    auto &msg = packet.read_audio_req();
    auto uid = msg.uid();
    auto fpath = msg.file_path();
    uint64_t fs = msg.sample_rate();

    if (!fpath.length())
    {
        rep.set_uid(uid);
        rep.set_msg_time(now);
        rep.set_success(false);
        (void)WSS.send(rep_p);
        return;
    }

    // success msg
    rep.set_uid(std::format("{}: {}", uid, fpath));
    rep.set_msg_time(now);
    rep.set_success(true);
    for (uint64_t i = 0; i < fs; i++)
    {
        rep.add_marker((i + 1) * 10);
    }
    (void)WSS.send(rep_p);
}
