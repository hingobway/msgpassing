#pragma once

#include "ws.h"

class newmod_t
{
  public:
    newmod_t();

  private:
    rpc_result_t<base::v1::ReadAudioRep> read_audio_req(const base::v1::ReadAudioReq &req);
};
