import * as buf from '@bufbuild/protobuf';
import { useEffect, useRef, useState, type FormEvent } from 'react';
import {
  EchoRequestSchema,
  EchoResponseSchema,
} from './protos/base/v1/msg/echo_pb';
import { PingSchema, PongSchema } from './protos/base/v1/msg/ping_pb';
import { TimeTickSchema } from './protos/base/v1/msg/time_tick_pb';
import {
  WS_URL,
  useAnyMessage,
  useMessage,
  useMessageBus,
  useWsStatus,
  type EnvelopeMsg,
  type Frame,
  type MsgCase,
  type WSStatus,
} from './ws';

const LOG_LIMIT = 200;
const BOTTOM_SLACK_PX = 24;

const STATUS_CLASS: Record<WSStatus, string> = {
  connecting: 'border-amber-400/40 text-amber-300',
  open: 'border-emerald-400/40 text-emerald-300',
  closed: 'border-red-400/40 text-red-300',
};

export default function App() {
  const bus = useMessageBus();
  const status = useWsStatus();
  const [log, setLog] = useState<LogEntry[]>([]);
  const [draft, setDraft] = useState('');
  const [rttMs, setRttMs] = useState<number | null>(null);
  const nextId = useRef(0);
  const scroller = useRef<HTMLDivElement>(null);
  const pinned = useRef(true);

  useAnyMessage((frame) => {
    const entry: LogEntry = {
      id: nextId.current++,
      direction: frame.direction,
      case: frame.msg.case,
      json: payloadJson(frame.msg),
      at: new Date().toLocaleTimeString(undefined, { hour12: false }),
    };
    setLog((prev) => [...prev, entry].slice(-LOG_LIMIT));
  });

  useMessage('pong', (pong) => {
    setRttMs(Date.now() - Number(pong.pingSentAtMs));
  });

  useEffect(() => {
    const el = scroller.current;
    if (el === null || !pinned.current) return;
    el.scrollTop = el.scrollHeight;
  }, [log]);

  const onScroll = () => {
    const el = scroller.current;
    if (el === null) return;
    pinned.current =
      el.scrollHeight - el.scrollTop - el.clientHeight < BOTTOM_SLACK_PX;
  };

  const sendPing = () => {
    bus.send('ping', buf.create(PingSchema, { sentAtMs: BigInt(Date.now()) }));
  };

  const sendEcho = (event: FormEvent<HTMLFormElement>) => {
    event.preventDefault();
    const text = draft.trim();
    if (text === '') return;
    bus.send(
      'echoRequest',
      buf.create(EchoRequestSchema, {
        text,
        sentAtMs: BigInt(Date.now()),
      }),
    );
    setDraft('');
  };

  const canSend = status === 'open';

  return (
    <div className="fixed inset-0 flex flex-col gap-3 p-4 *:rounded-md *:border *:border-zinc-400/25 *:bg-zinc-800">
      <header className="flex items-center justify-between gap-3 px-4 py-2">
        <div className="flex items-center gap-3">
          <span
            className={`rounded-md border px-2 py-0.5 font-mono text-xs ${STATUS_CLASS[status]}`}
          >
            {status}
          </span>
          <span className="font-mono text-xs text-zinc-400">{WS_URL}</span>
          <span className="font-mono text-xs text-zinc-500">
            rtt {rttMs === null ? '—' : `${rttMs} ms`}
          </span>
        </div>
        <button
          type="button"
          onClick={sendPing}
          disabled={!canSend}
          className="hover:border-twhite/60 rounded-md border border-zinc-400/25 px-3 py-1 focus:outline-none disabled:opacity-40"
        >
          ping
        </button>
      </header>

      <div
        ref={scroller}
        onScroll={onScroll}
        className="flex min-h-0 flex-1 flex-col gap-1 overflow-y-auto p-3 font-mono text-xs"
      >
        {log.length === 0 ? (
          <div className="m-auto text-zinc-500">no traffic yet</div>
        ) : (
          log.map((entry) => {
            const incoming = entry.direction === 'in';
            return (
              <div key={entry.id} className="flex items-baseline gap-2">
                <span
                  className={`w-8 shrink-0 ${incoming ? 'text-emerald-400' : 'text-sky-400'}`}
                >
                  {incoming ? '← in' : '→ out'}
                </span>
                <span className="shrink-0 text-zinc-500">{entry.at}</span>
                <span
                  className={`shrink-0 ${incoming ? 'text-emerald-300' : 'text-sky-300'}`}
                >
                  {entry.case}
                </span>
                <span className="break-all text-zinc-400">{entry.json}</span>
              </div>
            );
          })
        )}
      </div>

      <form onSubmit={sendEcho} className="flex gap-2 p-2">
        <input
          type="text"
          value={draft}
          onChange={(event) => setDraft(event.currentTarget.value)}
          placeholder="echo something..."
          className="focus:border-twhite/60 min-w-0 flex-1 rounded-md border border-zinc-400/25 bg-zinc-900 px-3 py-1.5 font-mono placeholder:text-zinc-500 focus:outline-none"
        />
        <button
          type="submit"
          disabled={!canSend || draft.trim() === ''}
          className="hover:border-twhite/60 rounded-md border border-zinc-400/25 px-4 py-1.5 focus:outline-none disabled:opacity-40"
        >
          send
        </button>
      </form>
    </div>
  );
}

function payloadJson(msg: EnvelopeMsg): string {
  switch (msg.case) {
    case 'ping':
      return JSON.stringify(buf.toJson(PingSchema, msg.value));
    case 'pong':
      return JSON.stringify(buf.toJson(PongSchema, msg.value));
    case 'echoRequest':
      return JSON.stringify(buf.toJson(EchoRequestSchema, msg.value));
    case 'echoResponse':
      return JSON.stringify(buf.toJson(EchoResponseSchema, msg.value));
    case 'timeTick':
      return JSON.stringify(buf.toJson(TimeTickSchema, msg.value));
  }
}

type LogEntry = {
  id: number;
  direction: Frame['direction'];
  case: MsgCase;
  json: string;
  at: string;
};
