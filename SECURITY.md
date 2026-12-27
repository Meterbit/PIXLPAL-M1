# Security

## Report a problem

Please do not write about a security problem in a public issue or discussion. Contact us privately through [meterbitcyb.com](https://meterbitcyb.com), and tell us:

- what someone could do with it
- how to repeat it
- the version, or the commit, that you used

Security fixes go into `main`. Older versions do not get them.

## What to know when you use an M1

- **The web page is for your home network.** A browser must enter the PIN from the panel before it can control the device. The connection is plain HTTP, though, so others in the same network may be able to read what is sent, including a key when you save it. Do not make the device reachable from the internet.
- **Keys are stored unencrypted in the normal build.** Someone who holds the device can read them. Use keys with a spending limit where you can, and revoke them before you give the device away.
- **A firmware file can contain keys.** See [Never share keys](CONTRIBUTING.md#never-share-keys).
