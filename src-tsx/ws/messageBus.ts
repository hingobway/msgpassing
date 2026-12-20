import * as buf from '@bufbuild/protobuf';
import type { MessageInitShape } from '@bufbuild/protobuf';
import type { GenMessage } from '@bufbuild/protobuf/codegenv2';
import { EnvelopeSchema, type Envelope } from '../protos/base/v1/envelope_pb';

/**
 * Owns one websocket, decodes inbound frames and dispatches them by oneof case,
 * and sends outbound frames built from a case and its payload.
 * Reconnects on its own until close() is called.
 */
export class MessageBus {
  private socket: WebSocket | null = null;
  private status: WSStatus = 'closed';
  private readonly statusListeners = new Set<StatusListener>();
  private readonly caseListeners = new Map<MsgCase, Set<CaseListener>>();
  private readonly frameListeners = new Set<FrameListener>();
  private reconnectDelayMs = RECONNECT_INITIAL_MS;
  private reconnectTimer: ReturnType<typeof setTimeout> | null = null;
  private stayConnected = false;
  private nextRequestId = 1n;
  private readonly pending = new Map<bigint, Pending>();

  constructor(readonly url: string = WS_URL) {}

  // arrow properties keep a stable identity, so consumers can pass them as a
  // subscribe/getSnapshot pair without resubscribing
  getStatus = (): WSStatus => this.status;

  subscribeStatus = (listener: StatusListener): (() => void) => {
    this.statusListeners.add(listener);
    return () => {
      this.statusListeners.delete(listener);
    };
  };

  connect(): void {
    this.stayConnected = true;
    if (this.socket !== null || this.reconnectTimer !== null) return;
    this.openSocket();
  }

  close(): void {
    this.stayConnected = false;
    this.reconnectDelayMs = RECONNECT_INITIAL_MS;
    if (this.reconnectTimer !== null) {
      clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
    const socket = this.socket;
    this.socket = null;
    this.setStatus('closed');
    socket?.close();
  }

  /**
   * send one message of the given case; returns false when the socket is not
   * open and the message is dropped.
   */
  send<C extends MsgCase>(msgCase: C, value: PayloadInit<C> = {}): boolean {
    return this.transmit(msgCase, value);
  }

  /**
   * send a request and resolve with its matching reply; never rejects — a
   * closed socket, a timeout, and a server error reply all land in error.
   * pass { envelope: true } to also receive the decoded reply envelope.
   */
  request<C extends MsgCase & `${string}Req`>(
    msgCase: C,
    value: PayloadInit<C>,
    opts: RequestOpts & { envelope: true },
  ): Promise<RequestResultEnvelope<Payload<ReplyCase<C>>>>;
  request<C extends MsgCase & `${string}Req`>(
    msgCase: C,
    value?: PayloadInit<C>,
    opts?: RequestOpts,
  ): Promise<RequestResult<Payload<ReplyCase<C>>>>;
  request<C extends MsgCase & `${string}Req`>(
    msgCase: C,
    value: PayloadInit<C> = {},
    opts: RequestOpts = {},
  ): Promise<SettledResult<Payload<ReplyCase<C>>>> {
    const id = this.nextRequestId++;
    const timeoutMs = opts.timeoutMs ?? DEFAULT_REQUEST_TIMEOUT_MS;
    const wantEnvelope = opts.envelope === true;
    return new Promise((resolve) => {
      const timer =
        timeoutMs === 0
          ? null
          : setTimeout(() => {
              if (!this.pending.delete(id)) return;
              resolve({
                ok: false,
                error: new BusError('TIMEOUT'),
                ...(wantEnvelope && { envelope: undefined }),
              });
            }, timeoutMs);
      this.pending.set(id, {
        settle: (result) =>
          resolve(result as SettledResult<Payload<ReplyCase<C>>>),
        timer,
        wantEnvelope,
      });
      if (!this.transmit(msgCase, value, id)) {
        this.pending.delete(id);
        if (timer !== null) clearTimeout(timer);
        resolve({
          ok: false,
          error: new BusError('NOT_CONNECTED'),
          ...(wantEnvelope && { envelope: undefined }),
        });
      }
    });
  }

  /** listen to inbound messages of one case */
  on<C extends MsgCase>(
    msgCase: C,
    handler: (value: Payload<C>) => void,
  ): () => void {
    let listeners = this.caseListeners.get(msgCase);
    if (listeners === undefined) {
      listeners = new Set();
      this.caseListeners.set(msgCase, listeners);
    }
    const bucket = listeners;
    // a bucket only ever holds listeners of its own case, so their payload type
    // is the one registered here
    const listener: CaseListener = (value) => handler(value as Payload<C>);
    bucket.add(listener);
    return () => {
      bucket.delete(listener);
      if (this.caseListeners.get(msgCase) === bucket && bucket.size === 0) {
        this.caseListeners.delete(msgCase);
      }
    };
  }

  /** listen to every frame, inbound and outbound */
  onAny(handler: FrameListener): () => void {
    const listener: FrameListener = (frame) => handler(frame);
    this.frameListeners.add(listener);
    return () => {
      this.frameListeners.delete(listener);
    };
  }

  private transmit<C extends MsgCase>(
    msgCase: C,
    value: PayloadInit<C>,
    id: bigint = 0n,
  ): boolean {
    const socket = this.socket;
    if (socket === null || socket.readyState !== WebSocket.OPEN) {
      console.warn(`[ws] socket is ${this.status}, dropped ${msgCase}`);
      return false;
    }
    // the caller registered this case with this payload type
    const msg = { case: msgCase, value } as EnvelopeMsg;
    const envelope = buf.create(EnvelopeSchema, {
      id,
      sentMs: BigInt(Date.now()),
      msg,
    });
    const built = envelope.msg;
    if (built.case === undefined) return false;
    socket.send(buf.toBinary(EnvelopeSchema, envelope));
    this.emitFrame({
      direction: 'out',
      msg: built,
      id: envelope.id,
      replyTo: envelope.replyTo,
      sentMs: envelope.sentMs,
    });
    return true;
  }

  private settleReply(envelope: Envelope, msg: EnvelopeMsg): boolean {
    const pending = this.pending.get(envelope.replyTo);
    if (pending === undefined) return false;
    this.pending.delete(envelope.replyTo);
    if (pending.timer !== null) clearTimeout(pending.timer);
    if (msg.case === 'error') {
      pending.settle({
        ok: false,
        error: new BusError(msg.value.code, msg.value.detail),
        ...(pending.wantEnvelope && { envelope }),
      });
    } else {
      pending.settle({
        ok: true,
        data: msg.value,
        ...(pending.wantEnvelope && { envelope }),
      });
    }
    return true;
  }

  private openSocket(): void {
    this.setStatus('connecting');
    const socket = new WebSocket(this.url);
    socket.binaryType = 'arraybuffer';
    this.socket = socket;

    socket.addEventListener('open', () => {
      if (this.socket !== socket) return;
      this.reconnectDelayMs = RECONNECT_INITIAL_MS;
      this.setStatus('open');
    });

    socket.addEventListener('message', (event) => {
      if (this.socket !== socket) return;
      this.receive(event.data);
    });

    socket.addEventListener('close', () => {
      if (this.socket !== socket) return;
      this.socket = null;
      this.setStatus('closed');
      this.scheduleReconnect();
    });
  }

  private scheduleReconnect(): void {
    if (!this.stayConnected || this.reconnectTimer !== null) return;
    const delay = this.reconnectDelayMs;
    this.reconnectDelayMs = Math.min(delay * 2, RECONNECT_MAX_MS);
    this.reconnectTimer = setTimeout(() => {
      this.reconnectTimer = null;
      this.openSocket();
    }, delay);
  }

  private receive(data: unknown): void {
    if (!(data instanceof ArrayBuffer)) {
      console.warn('[ws] dropped non-binary frame');
      return;
    }
    let envelope: Envelope;
    try {
      envelope = buf.fromBinary(EnvelopeSchema, new Uint8Array(data));
    } catch (error) {
      console.warn('[ws] dropped undecodable frame', error);
      return;
    }
    const { msg } = envelope;
    if (msg.case === undefined) {
      console.warn('[ws] dropped envelope without a msg case');
      return;
    }
    this.emitFrame({
      direction: 'in',
      msg,
      id: envelope.id,
      replyTo: envelope.replyTo,
      sentMs: envelope.sentMs,
    });
    if (envelope.replyTo !== 0n && this.settleReply(envelope, msg)) {
      return;
    }
    const listeners = this.caseListeners.get(msg.case);
    if (listeners === undefined) return;
    for (const listener of listeners) listener(msg.value);
  }

  private emitFrame(frame: Frame): void {
    for (const listener of this.frameListeners) listener(frame);
  }

  private setStatus(status: WSStatus): void {
    if (this.status === status) return;
    this.status = status;
    for (const listener of this.statusListeners) listener(status);
  }
}

export class BusError extends Error {
  constructor(
    readonly code: string,
    readonly detail: string = '',
  ) {
    super(detail ? `${code}: ${detail}` : code);
    this.name = 'BusError';
  }
}

export const WS_URL = 'ws://localhost:8081/ws';
const RECONNECT_INITIAL_MS = 500;
const RECONNECT_MAX_MS = 5000;
const DEFAULT_REQUEST_TIMEOUT_MS = 10_000;

export type WSStatus = 'connecting' | 'open' | 'closed';

/** the selected member of Envelope.msg, with the unset case removed */
export type EnvelopeMsg = Exclude<Envelope['msg'], { case: undefined }>;

/** oneof case names of Envelope.msg */
export type MsgCase = EnvelopeMsg['case'];

/** message type carried by a single oneof case */
export type Payload<C extends MsgCase> = Extract<
  EnvelopeMsg,
  { case: C }
>['value'];

type PayloadInit<C extends MsgCase> = MessageInitShape<GenMessage<Payload<C>>>;

/** reply case name for a `${name}Req` request case */
export type ReplyCase<C extends `${string}Req`> = C extends `${infer R}Req`
  ? Extract<MsgCase, `${R}Rep`>
  : never;

export type RequestOpts = { timeoutMs?: number; envelope?: boolean };

/** request() result: the reply payload, or the failure that replaced it.
 *  the undefined keys keep `const { data, error } = ...` destructurable and
 *  narrowing via a plain truthiness guard */
export type RequestResult<T> =
  | { ok: true; data: T; error?: undefined }
  | { ok: false; error: BusError; data?: undefined };

/** request() result with the reply envelope attached; envelope is undefined
 *  when no reply ever arrived (NOT_CONNECTED, TIMEOUT) */
export type RequestResultEnvelope<T> =
  | { ok: true; data: T; envelope: Envelope; error?: undefined }
  | {
      ok: false;
      error: BusError;
      envelope: Envelope | undefined;
      data?: undefined;
    };

/** one frame travelling over the socket, in either direction */
export type Frame = {
  direction: 'in' | 'out';
  msg: EnvelopeMsg;
  id: bigint;
  replyTo: bigint;
  sentMs: bigint;
};

/** callback for status subscriptions */
export type StatusListener = (status: WSStatus) => void;
/** callback for frames in either direction */
export type FrameListener = (frame: Frame) => void;

type CaseListener = (value: EnvelopeMsg['value']) => void;

/** request()'s settled shapes; the reply envelope rides along only when asked for */
type SettledResult<T> =
  | { ok: true; data: T; envelope?: Envelope }
  | { ok: false; error: BusError; envelope?: Envelope };

type Pending = {
  settle: (result: SettledResult<EnvelopeMsg['value']>) => void;
  timer: ReturnType<typeof setTimeout> | null;
  wantEnvelope: boolean;
};
