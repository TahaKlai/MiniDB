# MiniDB v0.1.0

First educational Linux x86-64 build for Ubuntu 24.04 with Python 3.12 and system libstdc++. Windows uses Ubuntu WSL2. No native Windows binary.

Verify with `sha256sum -c SHA256SUMS` next to the archive. Extract with `tar xzf minidb-linux-x86_64.tar.gz`, enter minidb-linux-x86_64 and run `bash start.sh`. Open http://127.0.0.1:50920 and use Compare. Stop with `bash stop.sh`. Run `./minidb example.db` for persistent SQL.

Includes the clustered primary tree, serialized redo transactions and disposable Studio. No concurrent sessions, online repair, upgrades or compatibility promises. Reserve .wal and .wal.tmp beside each database. Use trusted local files only. See GUIDE.md for limits and recovery assumptions.
