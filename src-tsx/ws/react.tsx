import {
  createContext,
  useContext,
  useEffect,
  useRef,
  useState,
  useSyncExternalStore,
  type ReactNode,
} from 'react';
import {
  MessageBus,
  type Frame,
  type MsgCase,
  type Payload,
  type WSStatus,
} from './messageBus';

const WsContext = createContext<MessageBus | null>(null);

/** owns the single bus instance for the tree */
export function WsProvider({ children }: { children: ReactNode }) {
  const [bus] = useState(() => new MessageBus());

  useEffect(() => {
    bus.connect();
    return () => bus.close();
  }, [bus]);

  return <WsContext.Provider value={bus}>{children}</WsContext.Provider>;
}

export function useMessageBus(): MessageBus {
  const bus = useContext(WsContext);
  if (bus === null) throw new Error('useMessageBus used outside WsProvider');
  return bus;
}

export function useWsStatus(): WSStatus {
  const bus = useMessageBus();
  return useSyncExternalStore(bus.subscribeStatus, bus.getStatus);
}

/** run handler for inbound messages of one case; the latest handler is always used */
export function useMessage<C extends MsgCase>(
  msgCase: C,
  handler: (value: Payload<C>) => void,
): void {
  const bus = useMessageBus();
  const latest = useRef(handler);

  useEffect(() => {
    latest.current = handler;
  });

  useEffect(
    () => bus.on(msgCase, (value) => latest.current(value)),
    [bus, msgCase],
  );
}

/** run handler for every frame, inbound and outbound */
export function useAnyMessage(handler: (frame: Frame) => void): void {
  const bus = useMessageBus();
  const latest = useRef(handler);

  useEffect(() => {
    latest.current = handler;
  });

  useEffect(() => bus.onAny((frame) => latest.current(frame)), [bus]);
}
