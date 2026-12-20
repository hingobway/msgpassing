import { useState } from 'react';
import App from './App';
import Atest from './mpp/Atest';
import { clsx } from './util/clx';

const ROUTES = {
  app: App,
  atest: Atest,
} as const satisfies Record<string, (...p: any[]) => any>;

type RouteId = keyof typeof ROUTES;

const ROUTE_IDS = Object.keys(ROUTES) as RouteId[];
const ROUTE_STORAGE_KEY = 'msgpass.route';

function loadRoute(): RouteId {
  const saved = sessionStorage.getItem(ROUTE_STORAGE_KEY);
  return ROUTE_IDS.includes(saved as RouteId) ? (saved as RouteId) : 'app';
}

export default function Router() {
  const [route, setRoute] = useState<RouteId>(loadRoute);
  const [open, setOpen] = useState(false);
  const Page = ROUTES[route];

  return (
    <>
      <Page />

      {/* ROUTER MENU */}
      <div className="fixed top-0 right-0 z-50 flex flex-col items-end gap-1.5">
        {/* corner button */}
        <button
          type="button"
          onClick={() => setOpen((value) => !value)}
          aria-label="switch page"
          aria-expanded={open}
          className="hover:border-twhite/40 origin-top-right rounded-bl-md border border-zinc-400/25 bg-zinc-900/90 p-1 text-zinc-300 transition-transform duration-150 hover:scale-125 focus:outline-none"
        >
          <MenuIcon className="h-2.5 w-2.5" />
        </button>

        {/* route menu */}
        {open && (
          <div className="flex min-w-24 flex-col rounded-md border border-zinc-400/25 bg-zinc-900 p-1 shadow-lg">
            {ROUTE_IDS.map((id) => (
              <button
                key={id}
                type="button"
                onClick={() => {
                  setRoute(id);
                  sessionStorage.setItem(ROUTE_STORAGE_KEY, id);
                  setOpen(false);
                }}
                className={clsx(
                  'rounded px-2 py-1 text-left font-mono text-xs hover:bg-zinc-800 focus:outline-none',
                  id === route ? 'text-sky-300' : 'text-zinc-300',
                )}
              >
                {id}
              </button>
            ))}
          </div>
        )}
      </div>
    </>
  );
}

function MenuIcon(props: React.ComponentPropsWithoutRef<'svg'>) {
  return (
    <svg viewBox="0 0 16 16" fill="currentColor" aria-hidden="true" {...props}>
      <rect x="2" y="3" width="12" height="1.5" rx="0.75" />
      <rect x="2" y="7.25" width="12" height="1.5" rx="0.75" />
      <rect x="2" y="11.5" width="12" height="1.5" rx="0.75" />
    </svg>
  );
}
