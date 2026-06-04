import React from 'react';
import ReactDOM from 'react-dom/client';
import App from './App';

import './globals.css';

import './ws';
import { procmsg } from './testmsg';
procmsg();

ReactDOM.createRoot(document.getElementById('root') as HTMLElement).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>,
);
