#!/usr/bin/env bash
set -euo pipefail
root="$(mktemp -d)"
port=22992
sshd_pid=""
cleanup() {
  if [[ -f "$root/sshd.pid" ]]; then sudo kill "$(cat "$root/sshd.pid")" 2>/dev/null || true; fi
  rm -rf "$root"
}
trap cleanup EXIT
mkdir -p "$root/home/.ssh" "$root/files"
chmod 700 "$root/home/.ssh"
ssh-keygen -q -t ed25519 -N '' -f "$root/home/.ssh/id_ed25519"
ssh-keygen -q -t ed25519 -N '' -f "$root/host"
cp "$root/home/.ssh/id_ed25519.pub" "$root/authorized_keys"
printf 'fixture\n' > "$root/files/input.txt"
user="$(id -un)"
printf '[127.0.0.1]:%s %s\n' "$port" "$(cut -d' ' -f1-2 "$root/host.pub")" > "$root/home/.ssh/known_hosts"
cat > "$root/sshd_config" <<EOF
Port $port
ListenAddress 127.0.0.1
HostKey $root/host
PidFile $root/sshd.pid
AuthorizedKeysFile $root/authorized_keys
StrictModes no
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin no
UsePAM yes
AllowUsers $user
Subsystem sftp internal-sftp
EOF
sudo mkdir -p /run/sshd
sudo /usr/sbin/sshd -f "$root/sshd_config" -E "$root/sshd.log"
HOME="$root/home" SSH_AUTH_SOCK= "$1" "sftp://$user@127.0.0.1:$port$root/files"
