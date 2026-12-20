#include "newmod.h"

#include <cstdint>

using base::v1::Envelope;

newmod_t::newmod_t()
{
    WSS.rpc(Envelope::kReadAudioReq, *this, &newmod_t::read_audio_req);
}

rpc_result_t<base::v1::ReadAudioRep> newmod_t::read_audio_req(const base::v1::ReadAudioReq &req)
{
    if (req.file_path().empty()) return msg_error("BAD_INPUT");

    base::v1::ReadAudioRep rep;
    rep.set_success(true);
    for (uint32_t i = 0; i < req.sample_rate(); ++i)
        rep.add_marker((i + 1) * 10);
    return rep;
}
