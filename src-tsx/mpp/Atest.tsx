import { useState } from 'react';
import {
  ReadAudioRepSchema,
  ReadAudioReqSchema,
} from '../protos/base/v1/msg/mpp_pb';
import { useMessage, useMessageBus } from '../ws';
import * as buf from '@bufbuild/protobuf';

export default function Atest() {
  const bus = useMessageBus();

  const [filePath, setFilePath] = useState('');
  const [sampleRate, setSampleRate] = useState('');
  const [resp, setResp] = useState('');

  function handleSubmit(e: React.SubmitEvent<HTMLFormElement>) {
    e.preventDefault();

    let sr = 0;
    try {
      sr = parseInt(sampleRate) || 0;
    } catch (_) {}

    const msg = buf.create(ReadAudioReqSchema, {
      uid: 'my-message-id',
      filePath: filePath,
      sampleRate: sr,
    });
    bus.send('readAudioReq', msg);
  }
  useMessage('readAudioRep', (v) => {
    const j = buf.toJson(ReadAudioRepSchema, v);
    setResp(JSON.stringify(j, undefined, 2));
  });

  return (
    <div className="flex min-h-dvh flex-col bg-linear-to-b from-zinc-900 to-zinc-950 p-4">
      <div className="border-twhite/10 flex flex-1 flex-col gap-8 rounded-lg border bg-zinc-800/50 p-8 shadow-sm">
        <form onSubmit={handleSubmit} className="flex max-w-64 flex-col gap-1">
          <input
            type="text"
            className="border-twhite/10 focus:border-twhite/40 rounded-lg border bg-zinc-900 px-2 py-1 text-white focus:outline-none"
            placeholder="file path"
            onChange={(e) => setFilePath(e.currentTarget.value)}
            value={filePath}
          />

          <input
            type="text"
            className="border-twhite/10 focus:border-twhite/40 rounded-lg border bg-zinc-900 px-2 py-1 text-white focus:outline-none"
            placeholder="Fs"
            onChange={(e) => setSampleRate(e.currentTarget.value)}
            value={sampleRate}
          />

          <button
            type="submit"
            className="border-twhite/10 focus:border-twhite/30 hover:border-twhite/20 mt-2 rounded-lg border bg-sky-800 px-4 py-1 shadow-2xl select-none hover:cursor-pointer focus:bg-sky-900 focus:outline-none"
          >
            send
          </button>
        </form>

        <pre className="text-xs">
          <code>{resp}</code>
        </pre>
      </div>
    </div>
  );
}
