import * as buf from '@bufbuild/protobuf';
import { SubmitEventHandler, useEffect, useRef, useState } from 'react';
import { EnvelopeSchema } from './protos/base/v1/envelope_pb';
import { clsx, clmx } from './util/clx';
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

const BUTTON_CLASS = clsx(
  'rounded-md border border-zinc-400/25 px-3 py-1 disabled:opacity-40',
  /* interaction */ 'hover:border-twhite/60 focus:outline-none',
);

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
  const pingSentAt = useRef(0);
  const scroller = useRef<HTMLDivElement>(null);
  const pinned = useRef(true);

  useAnyMessage((frame) => {
    const entry: LogEntry = {
      key: nextId.current++,
      direction: frame.direction,
      case: frame.msg.case,
      id: frame.id,
      replyTo: frame.replyTo,
      json: payloadJson(frame.msg),
      at: new Date().toLocaleTimeString(undefined, { hour12: false }),
    };
    setLog((prev) => [...prev, entry].slice(-LOG_LIMIT));
  });

  useMessage('pong', () => {
    setRttMs(Date.now() - pingSentAt.current);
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
    pingSentAt.current = Date.now();
    bus.send('ping');
  };

  const clearLog = () => {
    setLog([]);
    pinned.current = true;
  };

  const sendEcho: SubmitEventHandler<HTMLFormElement> = (e) => {
    e.preventDefault();
    const text = draft.trim();
    if (text === '') return;
    // a failed request shows up in the frame log as an error reply
    void bus.request('echoReq', { text });
    setDraft('');
  };

  const canSend = status === 'open';

  return (
    <div
      className={clsx(
        'fixed inset-0 flex flex-col gap-3 p-4',
        /* direct children */ '*:rounded-md *:border *:border-zinc-400/25 *:bg-zinc-800',
      )}
    >
      <header className="flex items-center justify-between gap-3 px-4 py-2">
        <div className="flex items-center gap-3">
          <span
            className={clsx(
              'rounded-md border px-2 py-0.5 font-mono text-xs',
              STATUS_CLASS[status],
            )}
          >
            {status}
          </span>
          <span className="font-mono text-xs text-zinc-400">{WS_URL}</span>
          <span className="font-mono text-xs text-zinc-500">
            rtt {rttMs === null ? '—' : `${rttMs} ms`}
          </span>
        </div>
        <div className="flex items-center gap-2">
          <button
            type="button"
            onClick={sendPing}
            disabled={!canSend}
            className={BUTTON_CLASS}
          >
            ping
          </button>
          <button
            type="button"
            onClick={clearLog}
            disabled={log.length === 0}
            className={BUTTON_CLASS}
          >
            clear
          </button>
        </div>
      </header>

      <div
        ref={scroller}
        onScroll={onScroll}
        className={clsx(
          'grid min-h-0 flex-1 gap-x-2 gap-y-1 overflow-y-auto p-3 font-mono text-xs',
          log.length === 0 ? 'content-center' : 'content-start',
        )}
        style={{
          gridTemplateColumns:
            'min-content min-content min-content minmax(0, 1fr)',
        }}
      >
        {log.length === 0 ? (
          <div className="col-span-full text-center text-zinc-500">
            no traffic yet
          </div>
        ) : (
          log.map((entry) => {
            const incoming = entry.direction === 'in';
            return (
              <div
                key={entry.key}
                className="col-span-full grid grid-cols-subgrid items-baseline"
              >
                <span
                  className={clsx(
                    'text-nowrap',
                    incoming ? 'text-emerald-400' : 'text-sky-400',
                  )}
                >
                  {incoming ? '← in' : '→ out'}
                </span>
                <span className="text-zinc-500">{entry.at}</span>
                <span
                  className={clsx(
                    incoming ? 'text-emerald-300' : 'text-sky-300',
                  )}
                >
                  {entry.case}
                  {entry.id !== 0n && (
                    <span className="ml-1 text-zinc-500">
                      #{entry.id.toString()}
                    </span>
                  )}
                  {entry.replyTo !== 0n && (
                    <span className="ml-1 text-zinc-500">
                      ↩{entry.replyTo.toString()}
                    </span>
                  )}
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
          className={clsx(
            'min-w-0 flex-1 rounded-md border border-zinc-400/25 bg-zinc-900 px-3 py-1.5 font-mono placeholder:text-zinc-500',
            /* focus states */ 'focus:border-twhite/60 focus:outline-none',
          )}
        />
        <button
          type="submit"
          disabled={!canSend || draft.trim() === ''}
          className={clmx(BUTTON_CLASS, 'px-4 py-1.5')}
        >
          send
        </button>
      </form>
    </div>
  );
}

function payloadJson(msg: EnvelopeMsg): string {
  const envelope = buf.create(EnvelopeSchema, { msg });
  const json = buf.toJson(EnvelopeSchema, envelope);
  return JSON.stringify((json as any)[msg.case]);
}

type LogEntry = {
  key: number;
  direction: Frame['direction'];
  case: MsgCase;
  id: bigint;
  replyTo: bigint;
  json: string;
  at: string;
};
