import * as buf from '@bufbuild/protobuf';
import { BaseMessage, BaseMessageSchema } from './protos/base/v1/msg_pb';

const ws = new WebSocket('http://localhost:8081/ws');

let pingInterval: any;

ws.addEventListener('open', () => {
  console.log('CONNECTED');
  const types = [
    'type1',
    'type2',
  ] as const satisfies BaseMessage['msg']['case'][];
  let current = 0;
  pingInterval = setInterval(() => {
    let msg;
    const curtype = types[current++ % types.length];
    switch (curtype) {
      case 'type1':
        {
          msg = buf.create(BaseMessageSchema, {
            msg: {
              case: curtype,
              value: {
                hello: 'hi type 1 !!!',
              },
            },
          });
        }
        break;

      case 'type2':
        {
          msg = buf.create(BaseMessageSchema, {
            msg: {
              case: curtype,
              value: {
                hello: 'hi type 2 !!!',
                status: true,
              },
            },
          });
        }
        break;
    }

    ws.send(buf.toBinary(BaseMessageSchema, msg));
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
