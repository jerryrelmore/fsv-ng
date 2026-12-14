"""Read-only SFTP backend; no remote shell commands or automatic host trust."""
from contextlib import contextmanager
from dataclasses import dataclass
from urllib.parse import urlsplit, quote, unquote
import os, posixpath, stat, errno
from collections import deque

@dataclass(frozen=True)
class Remote:
    host: str
    user: str
    port: int
    path: str
    def uri(self, path=None):
        host=f'[{self.host}]' if ':' in self.host else self.host
        return f'sftp://{quote(self.user,safe="")}@{host}'+(f':{self.port}' if self.port!=22 else '')+quote(self.path if path is None else path,safe='/')

def is_remote(path):return str(path).startswith(('sftp://','ssh://'))
def parse(path):
    u=urlsplit(path)
    if u.scheme not in ('ssh','sftp') or not u.hostname or not u.username or u.password is not None or u.query or u.fragment:
        raise ValueError('Use sftp://username@host:port/absolute/path (no password, query or fragment).')
    p=unquote(u.path or '/')
    if '\0' in p or not p.startswith('/'):raise ValueError('Remote path must be absolute.')
    port=u.port if u.port is not None else 22
    if not 1<=port<=65535:raise ValueError('Invalid SSH port.')
    return Remote(u.hostname,unquote(u.username),port,posixpath.normpath(p))
def normalize(path):return parse(path).uri() if is_remote(path) else os.path.abspath(os.path.expanduser(path))
def parent(path):
    if is_remote(path):
        r=parse(path);return r.uri(posixpath.dirname(r.path.rstrip('/')) or '/')
    return os.path.dirname(path)
def name(path):
    if is_remote(path):
        r=parse(path);return posixpath.basename(r.path.rstrip('/')) or f'{r.host} /'
    return os.path.basename(path) or path

@contextmanager
def connect(remote):
    import paramiko
    client=paramiko.SSHClient()
    try:
        client.load_system_host_keys()
        system_hosts = os.path.join(os.environ.get('ProgramData', r'C:\ProgramData'), 'ssh', 'ssh_known_hosts') if os.name == 'nt' else '/etc/ssh/ssh_known_hosts'
        if os.path.isfile(system_hosts):client.load_system_host_keys(system_hosts)
        client.set_missing_host_key_policy(paramiko.RejectPolicy())
        client.connect(remote.host,port=remote.port,username=remote.user,timeout=8,banner_timeout=8,auth_timeout=8,allow_agent=True,look_for_keys=True)
        with client.open_sftp() as sftp:
            sftp.get_channel().settimeout(12)
            yield sftp
    finally:client.close()

def scan_remote(path, *, limit=100000, cross_mounts=False, cancelled=lambda:False, progress=lambda n:None):
    from .model import Node, Scan, Cancelled
    r=parse(path)
    with connect(r) as sftp:
        return scan_sftp(sftp,r,limit=limit,cancelled=cancelled,progress=progress)

def scan_sftp(sftp,r,*,limit=100000,cancelled=lambda:False,progress=lambda n:None):
    from .model import Node, Scan, Cancelled
    if cancelled():raise Cancelled()
    # Explicitly chosen root may be a symlink; do not follow links below it.
    p=sftp.normalize(r.path); st=sftp.stat(p)
    if not stat.S_ISDIR(st.st_mode or 0):raise NotADirectoryError(p)
    root=Node(r.uri(p),'dir',mtime=st.st_mtime or 0)
    nodes=[root]; queue=deque([(root,p,0)]);errors=0;limited=False
    while queue:
        if cancelled():raise Cancelled()
        n,p,d=queue.popleft()
        if len(nodes)>=limit or d>=64:n.partial=True;n.issue='Scan entry/depth limit';limited=True;continue
        try:
            # listdir_iter bounds memory and pipelines SFTP requests.
            entries=sftp.listdir_iter(p,read_aheads=8)
            try:
                for a in entries:
                    if cancelled():raise Cancelled()
                    if len(nodes)>=limit:n.partial=True;n.issue='Scan entry limit';limited=True;break
                    f=a.filename
                    if f in ('.','..') or '/' in f or '\0' in f:continue
                    child=posixpath.join(p,f);m=a.st_mode or 0
                    kind='dir' if stat.S_ISDIR(m) else 'link' if stat.S_ISLNK(m) else 'file' if stat.S_ISREG(m) else 'special' if m else 'unknown'
                    c=Node(r.uri(child),kind,0 if kind=='dir' else (a.st_size or 0),a.st_mtime or 0,partial=kind=='unknown')
                    n.children.append(c);nodes.append(c)
                    if kind=='dir':queue.append((c,child,d+1))
                    if len(nodes)%512==0:progress(len(nodes))
            finally:
                # Paramiko's generator can leave outstanding requests after an
                # early break. Drain only when needed; close session on limit.
                if hasattr(entries,'close'):entries.close()
        except OSError as e:
            if e.errno not in (errno.EACCES,errno.EPERM,errno.ENOENT,errno.ENOTDIR):raise
            n.issue=str(e);n.partial=True;errors+=1
    for n in reversed(nodes):
        n.total=n.size+sum(c.total for c in n.children);n.count=1+sum(c.count for c in n.children)
        n.partial=n.partial or any(c.partial for c in n.children)
        n.children.sort(key=lambda c:(c.kind!='dir',-c.total,c.name.casefold()))
    progress(len(nodes));return Scan(root,len(nodes),errors,0,limited)
