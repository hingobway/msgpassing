#pragma once

#include "base/v1/envelope.pb.h"

class newmod_t
{
  public:
    newmod_t();

  private:
    void read_audio_req(const base::v1::Envelope &c);
};
