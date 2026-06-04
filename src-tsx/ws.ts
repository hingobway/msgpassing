const ws = new WebSocket('http://localhost:8081/ws');

let pingInterval: any;

ws.addEventListener('open', () => {
  console.log('CONNECTED');
  pingInterval = setInterval(() => {
    ws.send('hi there!!');
  }, 1000);
});

ws.addEventListener('error', (e) => {
  console.log(`ERROR`, e);
});

ws.addEventListener('message', (e) => {
  console.log(`RECEIVED: ${e.data}`);
});

ws.addEventListener('close', () => {
  console.log('DISCONNECTED');
  clearInterval(pingInterval);
});
