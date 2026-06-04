import * as buf from '@bufbuild/protobuf';
import { User_Role, UserSchema } from './protos/base/v1/user_pb';
import { useMemo, useState } from 'react';

export default function App() {
  const [binIn, setBinIn] = useState('');

  const mymsg = useMemo(() => {
    // const msg = buf.create(UserSchema, {
    //   name: 'my name',
    // });
    try {
      const data = Uint8Array.fromHex(binIn);
      const user = buf.fromBinary(UserSchema, data);
      return user;
    } catch (err) {
      console.log(err);
      return null;
    }
  }, [binIn]);

  return (
    <>
      <div className="fixed inset-0 gap-4 flex flex-col p-4 *:bg-zinc-800 *:border *:border-zinc-400/25 *:rounded-md">
        <input
          type="text"
          placeholder="drop a msg hexdump here..."
          value={binIn}
          onChange={(e) => setBinIn(e.currentTarget.value)}
          className="p-2 focus:outline-none font-mono focus:border-twhite/60"
        />
        <div className="flex-1 p-4">
          {mymsg !== null ? (
            <pre className="">
              <code>
                age={mymsg.age}, is set ={' '}
                {String(buf.isFieldSet(mymsg, UserSchema.field.age))}
                <br />
                role={User_Role[mymsg.role]}, is set ={' '}
                {String(buf.isFieldSet(mymsg, UserSchema.field.role))}
                <br />
                <br />
                {JSON.stringify(buf.toJson(UserSchema, mymsg), undefined, 2)}
              </code>
            </pre>
          ) : (
            <div className="text-red-500">invalid message</div>
          )}
        </div>
      </div>
    </>
  );
}
