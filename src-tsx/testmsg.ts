import * as buf from '@bufbuild/protobuf';
import { BaseMessageSchema } from './protos/base/v1/msg_pb';

export function procmsg() {
  const { msg } = buf.fromBinary(
    BaseMessageSchema,
    Uint8Array.fromHex('1215080112116D79206D65737361676520746F20796F75'),
  );

  switch (msg.case) {
    case 'type1':
      {
        console.log(`${msg.case} message handler`);
        console.log(`hello=${msg.value.hello}`);
      }
      break;
    case 'type2':
      {
        console.log(`${msg.case} message handler`);
        console.log(`hello=${msg.value.hello}`);
        console.log(`status=${msg.value.status}`);
      }
      break;
    default:
      {
        console.log('message was unset');
      }
      break;
  }

  // buf.is
}
