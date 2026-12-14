"""Bounded, read-only preview payloads. Never execute or render HTML."""
import os, stat, mimetypes, tempfile, shutil
from .network import is_remote, parse, connect
from contextlib import contextmanager
from .platform_files import open_fd
TEXT_LIMIT=128*1024
IMAGE_LIMIT=16*1024*1024
MEDIA_LIMIT=64*1024*1024
TEXT_EXT={'.py','.sh','.json','.yaml','.yml','.toml','.ini','.conf','.log','.md','.csv','.xml','.html','.css','.js','.ts','.c','.h','.cpp','.rs','.go','.service','.desktop','.sql'}
IMAGE_EXT={'.png','.jpg','.jpeg','.webp','.bmp','.gif','.tif','.tiff','.ico'}

def category(name):
    ext=os.path.splitext(name.lower())[1];mime=mimetypes.guess_type(name)[0] or ''
    if ext in IMAGE_EXT:return 'image'
    if ext in {'.mp3','.wav','.flac','.ogg','.m4a','.aac','.mp4','.mkv','.webm','.avi','.mov','.mpeg','.mpg'} or mime.startswith(('audio/','video/')):return 'media'
    if mime.startswith('text/') or ext in TEXT_EXT:return 'text'
    return 'unknown'

@contextmanager
def open_regular(path):
    if is_remote(path):
        r=parse(path)
        with connect(r) as s:
            if not stat.S_ISREG(s.lstat(r.path).st_mode or 0):raise ValueError('Not a regular file')
            with s.open(r.path,'rb') as f:
                if not stat.S_ISREG(f.stat().st_mode or 0):raise ValueError('Not a regular file')
                yield f,f.stat().st_size
    else:
        fd=open_fd(path)
        with os.fdopen(fd,'rb') as f:
            st=os.fstat(f.fileno())
            if not stat.S_ISREG(st.st_mode):raise ValueError('Not a regular file')
            yield f,st.st_size

def load(path,name,media=False):
    kind=category(name)
    if kind=='media' and not media:return ('media',path,None)
    with open_regular(path) as (f,size):
        if kind=='image':
            if size is None or size>IMAGE_LIMIT:raise ValueError('Image exceeds 16 MiB preview limit')
            data=f.read(IMAGE_LIMIT+1)
            if len(data)>IMAGE_LIMIT:raise ValueError('Image exceeds preview limit')
            return kind,data,None
        if kind=='media':
            if size is None or size>MEDIA_LIMIT:raise ValueError('Remote media exceeds 64 MiB preview limit')
            temp=tempfile.TemporaryDirectory(prefix='fsv-preview-')
            try:
                dst=os.path.join(temp.name,'media'+os.path.splitext(name)[1]);remaining=MEDIA_LIMIT
                with open(dst,'wb') as out:
                    while True:
                        chunk=f.read(min(256*1024,remaining+1))
                        if not chunk:break
                        remaining-=len(chunk)
                        if remaining<0:raise ValueError('Media exceeds preview limit')
                        out.write(chunk)
                return 'media',dst,temp
            except BaseException:temp.cleanup();raise
        data=f.read(TEXT_LIMIT+1);truncated=len(data)>TEXT_LIMIT or (size is not None and size>TEXT_LIMIT);data=data[:TEXT_LIMIT]
        if b'\0' in data and not data.startswith((b'\xff\xfe',b'\xfe\xff')):return 'info','Binary file; no inline preview.',None
        try:text=data.decode('utf-16' if data.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig')
        except UnicodeError:
            if kind=='unknown':return 'info','Binary or unsupported text encoding.',None
            text=data.decode('utf-8',errors='replace')
        if kind=='unknown' and sum(not c.isprintable() and c not in '\n\r\t' for c in text)>max(2,len(text)*.02):return 'info','Binary file; no inline preview.',None
        return 'text',text+('\n\n[Preview truncated at 128 KiB]' if truncated else ''),None
