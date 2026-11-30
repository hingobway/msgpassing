import { type ReactNode } from 'react';
import { WsProvider } from './ws';

// the one composition point for context providers
export function Providers({ children }: { children: ReactNode }) {
  return (
    <WsProvider>
      {/**/}
      {children}
    </WsProvider>
  );
}
