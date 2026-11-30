import * as buf from '@bufbuild/protobuf';
import { EnvelopeSchema, type Envelope } from '../protos/base/v1/envelope_pb';

export const WS_URL = 'ws://localhost:8081/ws';
const RECONNECT_INITIAL_MS = 500;
const RECONNECT_MAX_MS = 5000;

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
  send<C extends MsgCase>(msgCase: C, value: Payload<C>): boolean {
    const socket = this.socket;
    if (socket === null || socket.readyState !== WebSocket.OPEN) {
      console.warn(`[ws] socket is ${this.status}, dropped ${msgCase}`);
      return false;
    }
    // the caller registered this case with this payload type
    const msg = { case: msgCase, value } as EnvelopeMsg;
    socket.send(
      buf.toBinary(EnvelopeSchema, buf.create(EnvelopeSchema, { msg })),
    );
    this.emitFrame({ direction: 'out', msg });
    return true;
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
    this.emitFrame({ direction: 'in', msg });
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

/** one frame travelling over the socket, in either direction */
export type Frame = {
  direction: 'in' | 'out';
  msg: EnvelopeMsg;
};

/** callback for status subscriptions */
export type StatusListener = (status: WSStatus) => void;
/** callback for frames in either direction */
export type FrameListener = (frame: Frame) => void;

type CaseListener = (value: EnvelopeMsg['value']) => void;
