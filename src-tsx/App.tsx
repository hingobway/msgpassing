import * as buf from '@bufbuild/protobuf';
import { User_Role, UserSchema } from './protos/base/v1/user_pb';
import { useMemo } from 'react';

export default function App() {
  const mymsg = useMemo(() => {
    const msg = buf.create(UserSchema, {
      name: 'hi',
      // age: 3,
      role: User_Role.CONTRIBUTOR,
      notes: [
        {
          body: 'hi',
        },
        {
          body: 'notes 2',
        },
      ],
    });

    const abin = buf.toBinary(UserSchema, msg);
    const aback = buf.fromBinary(UserSchema, abin);

    console.log(
      `SIZE: ${abin.length}, JS SIZE: ${buf.toJsonString(UserSchema, msg).length}`,
    );

    // console.log(JSON.stringify(buf.toJson(UserSchema, abc), undefined, 2));
    console.log(buf.toJsonString(UserSchema, msg));

    return aback;
  }, []);

  return (
    <>
      <div className="fixed inset-0 flex flex-col p-4">
        <div className="bg-zinc-800 border border-zinc-400/25 flex-1 rounded-md">
          <pre className="p-4">
            <code>
              age={mymsg.age}, is set ={' '}
              {String(buf.isFieldSet(mymsg, UserSchema.field.age))}
              <br />
              role={User_Role[mymsg.role]}, is set ={' '}
              {String(buf.isFieldSet(mymsg, UserSchema.field.role))}
            </code>
          </pre>
        </div>
      </div>
    </>
  );
}
