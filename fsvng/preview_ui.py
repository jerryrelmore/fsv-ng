"""Qt preview dialog; remote transfer and file reads run off the UI thread."""
import threading
from PyQt6.QtCore import QObject, pyqtSignal, Qt, QUrl, QByteArray, QBuffer, QIODevice, QSize
from PyQt6.QtGui import QImageReader, QPixmap
from PyQt6.QtWidgets import QDialog, QVBoxLayout, QLabel, QPlainTextEdit, QPushButton, QSlider, QHBoxLayout
from .preview import load, category, open_regular
from .network import is_remote

def decode_image(value,width,height):
    data=QByteArray(value);buf=QBuffer();buf.setData(data);buf.open(QIODevice.OpenModeFlag.ReadOnly)
    reader=QImageReader(buf);reader.setAutoTransform(True);size=reader.size()
    if not size.isValid() or size.width()*size.height()>40_000_000:
        raise ValueError('Unsupported image or image exceeds 40 megapixels.')
    scaled=size.scaled(QSize(width,height),Qt.AspectRatioMode.KeepAspectRatio)
    if scaled.width()<size.width() or scaled.height()<size.height():reader.setScaledSize(scaled)
    img=reader.read()
    if img.isNull():raise ValueError(reader.errorString())
    return img,size

class Delivery(QObject):
    ready=pyqtSignal(object)

class PreviewDialog(QDialog):
    def __init__(self,node,parent=None):
        super().__init__(parent);self.node=node;self.setWindowTitle('Preview — '+node.name);self.resize(800,600)
        self.body=QVBoxLayout(self);self.info=QLabel('Loading preview…');self.info.setWordWrap(True);self.info.setTextFormat(Qt.TextFormat.PlainText);self.body.addWidget(self.info)
        self.temp=None;self.player=None;self.closed=False;self.delivery=Delivery();self.delivery.ready.connect(self.show_result)
        self.close_btn=QPushButton('Close');self.close_btn.clicked.connect(self.reject);self.body.addWidget(self.close_btn)
        if category(node.name)=='media' and is_remote(node.path):
            self.info.setText('Remote media: download a temporary copy (maximum 64 MiB) for playback.');self.download=QPushButton('Load media');self.body.insertWidget(1,self.download);self.download.clicked.connect(self.start_media)
        else:self.start(False)
    def start_media(self):
        self.download.setEnabled(False);self.info.setText('Downloading bounded media preview…');self.start(True)
    def start(self,media):
        delivery=self.delivery;node=self.node
        def work():
            try:
                if category(node.name)=='media' and not is_remote(node.path):
                    with open_regular(node.path):pass
                result=load(node.path,node.name,media)
            except Exception as e:result=('info',str(e),None)
            delivery.ready.emit(result)
        threading.Thread(target=work,daemon=True).start()
    def show_result(self,result):
        kind,value,temp=result
        if self.closed:
            if temp:temp.cleanup()
            return
        self.temp=temp
        if kind=='image':
            # Read dimensions before decode; cap pixel count and decoded memory.
            try:img,size=decode_image(value,720,490)
            except ValueError as e:self.info.setText(str(e));return
            self.info.setText(f'{size.width()} × {size.height()} pixels');label=QLabel();label.setAlignment(Qt.AlignmentFlag.AlignCenter);label.setPixmap(QPixmap.fromImage(img));self.body.insertWidget(1,label,1)
        elif kind=='text':
            self.info.setText('Read-only text preview');editor=QPlainTextEdit();editor.setReadOnly(True);editor.setPlainText(value);self.body.insertWidget(1,editor,1)
        elif kind=='media':
            try:
                from PyQt6.QtMultimedia import QMediaPlayer,QAudioOutput
                from PyQt6.QtMultimediaWidgets import QVideoWidget
            except ImportError:self.info.setText('Media preview needs python3-pyqt6.qtmultimedia and Qt multimedia plugins.');return
            self.info.setText('Media preview — press Play');self.player=QMediaPlayer(self);self.audio=QAudioOutput(self);self.audio.setVolume(.5);self.player.setAudioOutput(self.audio)
            video=QVideoWidget();self.body.insertWidget(1,video,1);self.player.setVideoOutput(video);self.player.setSource(QUrl.fromLocalFile(value))
            controls=QHBoxLayout();play=QPushButton('Play');pause=QPushButton('Pause');play.clicked.connect(self.player.play);pause.clicked.connect(self.player.pause);controls.addWidget(play);controls.addWidget(pause)
            seek=QSlider(Qt.Orientation.Horizontal);seek.setRange(0,1000);controls.addWidget(seek,1);self.body.insertLayout(2,controls)
            seek.sliderMoved.connect(lambda v:self.player.setPosition(int(v*self.player.duration()/1000)))
            self.player.positionChanged.connect(lambda v:seek.setValue(int(v*1000/max(1,self.player.duration()))) if not seek.isSliderDown() else None)
            self.player.errorOccurred.connect(lambda _,message:self.info.setText(message))
        else:self.info.setText(value)
    def done(self,r):
        self.closed=True
        if self.player:self.player.stop();self.player.setSource(QUrl())
        if self.temp:self.temp.cleanup();self.temp=None
        super().done(r)
