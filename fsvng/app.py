import argparse, os, sys, threading, datetime
from PyQt6.QtCore import Qt, QObject, QThread, pyqtSignal, QUrl, QTimer, QFileSystemWatcher
from PyQt6.QtGui import QSurfaceFormat, QDesktopServices, QAction, QKeySequence, QColor, QIcon, QBrush, QPixmap
from PyQt6.QtWidgets import (QApplication,QMainWindow,QWidget,QVBoxLayout,QHBoxLayout,QSplitter,QTreeWidget,QTreeWidgetItem,QLabel,QLineEdit,QPushButton,QComboBox,QSpinBox,QCheckBox,QFileDialog,QMessageBox,QProgressBar,QToolBar,QAbstractItemView,QDockWidget,QPlainTextEdit,QInputDialog)
from .model import scan, layout, human, Cancelled, color
from .render import View
from .network import is_remote, normalize, parent, scan_remote, parse, Remote
from .live import index, changes, signature
from .preview_ui import PreviewDialog, Delivery, decode_image
from .preview import category, load
from . import __version__

STYLE='''QMainWindow,QWidget {background:#111b29;color:#d6e5f0;font-size:13px;} QToolBar {background:#182637;border:0;spacing:5px;padding:6px;} QToolButton,QPushButton {background:#22364a;border:1px solid #344b60;border-radius:5px;padding:6px 10px;} QToolButton:hover,QPushButton:hover {background:#31506a;} QLineEdit,QComboBox,QSpinBox {background:#0d1724;border:1px solid #344b60;border-radius:4px;padding:6px;color:#e5f1fa;} QTreeWidget {background:#0e1825;border:1px solid #2a3b4c;alternate-background-color:#142131;} QTreeWidget::item {padding:5px 2px;} QTreeWidget::item:selected {background:#31536b;color:white;} QHeaderView::section {background:#203246;color:#b2c8db;padding:6px;border:0;} QSplitter::handle {background:#2d4054;width:3px;} QStatusBar {background:#182637;} QProgressBar {border:1px solid #344b60;border-radius:4px;text-align:center;} QProgressBar::chunk {background:#3d9eae;} QMenuBar,QMenu {background:#182637;color:#d6e5f0;} QMenu::item:selected {background:#31536b;}'''

def display(s):return s.encode('utf-8','replace').decode('utf-8')

class Worker(QObject):
    done=pyqtSignal(object); error=pyqtSignal(str); progress=pyqtSignal(int); finished=pyqtSignal()
    def __init__(self,path,limit,cross):super().__init__();self.path=path;self.limit=limit;self.cross=cross;self.stop=threading.Event()
    def run(self):
        try:self.done.emit((scan_remote if is_remote(self.path) else scan)(self.path,limit=self.limit,cross_mounts=self.cross,cancelled=self.stop.is_set,progress=self.progress.emit))
        except Cancelled:pass
        except Exception as e:self.error.emit(display(str(e)))
        finally:self.finished.emit()

class Entry(QTreeWidgetItem):
    def __init__(self,n):
        super().__init__([display(n.name),('≥ ' if n.partial else '')+human(n.total),n.kind]);self.node=n
    def __lt__(self,other):
        col=self.treeWidget().sortColumn()
        if col==1:return self.node.total<other.node.total
        return super().__lt__(other)

class Window(QMainWindow):
    def __init__(self,path,limit,cross,smoke=False):
        super().__init__(); self.setWindowTitle(f'FSV-NG {__version__} • File System Visualizer');self.resize(1450,880);self.setMinimumSize(850,560)
        self.limit=limit;self.cross=cross;self.height_scaling='size';self.result=None;self.focus=None;self.selection=None;self.history=[];self.thread=None;self.worker=None;self.pending=None;self.rows={};self.smoke=smoke;self.closing=False;self.refreshing=False;self.activity=[];self.recent={};self.preview_dialog=None
        self.view=View();self.view.selected.connect(self.select);self.view.activated.connect(self.activate);self.view.failed.connect(self.gl_failed);self.view.warning.connect(lambda msg: self.statusBar().showMessage(msg,10000))
        tb=QToolBar('Navigation');tb.setMovable(False);self.addToolBar(tb)
        def action(label,fn,shortcut=None):
            a=QAction(label,self);a.triggered.connect(fn)
            if shortcut:a.setShortcut(QKeySequence(shortcut))
            tb.addAction(a);return a
        self.back_action=action('← Back',self.back,'Alt+Left');self.up_action=action('↑ Parent',self.parent_dir,'Alt+Up');action('⌂ Home',lambda:self.start_scan(os.path.expanduser('~')));action('Choose…',self.choose,'Ctrl+O');action('Rescan',self.rescan,'Ctrl+R');action('Fit',self.view.fit,'F');tb.addSeparator()
        self.mode=QComboBox();self.mode.addItems(['MapV • treemap','TreeV • platforms']);self.mode.currentIndexChanged.connect(self.relayout);tb.addWidget(self.mode)
        tb.addWidget(QLabel('  Depth '));self.depth=QSpinBox();self.depth.setRange(1,5);self.depth.setValue(2);self.depth.valueChanged.connect(self.relayout);tb.addWidget(self.depth)
        tb.addWidget(QLabel('  Color '));self.scheme=QComboBox();self.scheme.addItems(['Type','Size','Age']);self.scheme.currentIndexChanged.connect(self.relayout);tb.addWidget(self.scheme)
        self.labels=QCheckBox('Labels');self.labels.setChecked(True);self.labels.toggled.connect(self.toggle_labels);tb.addWidget(self.labels)
        filemenu=self.menuBar().addMenu('File');open_action=QAction('Open directory…',self);open_action.setShortcut(QKeySequence('Ctrl+Shift+O'));open_action.triggered.connect(self.choose);filemenu.addAction(open_action);remote_action=QAction('Connect to LAN device…',self);remote_action.triggered.connect(self.remote_dialog);filemenu.addAction(remote_action);quit_action=QAction('Quit',self);quit_action.setShortcut(QKeySequence('Ctrl+Q'));quit_action.triggered.connect(self.close);filemenu.addAction(quit_action)
        viewmenu=self.menuBar().addMenu('View')
        def toggle(label,checked,fn,shortcut=None):
            a=QAction(label,self);a.setCheckable(True);a.setChecked(checked);a.toggled.connect(fn)
            if shortcut:a.setShortcut(QKeySequence(shortcut))
            viewmenu.addAction(a);return a
        def flag(name,on):setattr(self.view,name,on);self.view.update()
        toggle('Minimap',True,lambda on:flag('minimap',on),'M')
        toggle('Smooth camera motion',True,self.view.set_animation)
        toggle('Ground grid',True,lambda on:flag('ground',on),'G')
        self.live_action=toggle('Live filesystem monitoring',not smoke,self.toggle_live)
        shadows=viewmenu.addMenu('Shadow quality')
        from PyQt6.QtGui import QActionGroup
        heights=viewmenu.addMenu('Block height')
        heightgroup=QActionGroup(self);heightgroup.setExclusive(True);self.height_actions={}
        for label,scaling in [('Size-based (logarithmic)','size'),('Uniform','uniform')]:
            a=QAction(label,self);a.setCheckable(True);a.setChecked(scaling==self.height_scaling);heightgroup.addAction(a);heights.addAction(a);self.height_actions[scaling]=a
            a.triggered.connect(lambda checked,s=scaling:self.set_height_scaling(s))
        navmenu=viewmenu.addMenu('Camera mode'); navgroup=QActionGroup(self); navgroup.setExclusive(True); self.nav_actions={}
        for label,mode,key in [('Orbit','orbit','Ctrl+1'),('First-person walk','walk','Ctrl+2'),('First-person fly','fly','Ctrl+3')]:
            a=QAction(label,self); a.setCheckable(True); a.setChecked(mode=='orbit'); a.setShortcut(QKeySequence(key)); navgroup.addAction(a);navmenu.addAction(a);self.nav_actions[mode]=a; a.triggered.connect(lambda checked,m=mode:self.view.set_navigation(m))
        self.view.navigation_changed.connect(lambda mode:self.nav_actions[mode].setChecked(True))
        explore_action=action('Explore',self.view.cycle_navigation); self.view.navigation_changed.connect(lambda mode:explore_action.setText({'orbit':'Explore','walk':'Walk → Fly','fly':'Fly → Orbit'}[mode]))
        group=QActionGroup(self);group.setExclusive(True)
        for label,size in [('Off',0),('Low (1024)',1024),('High (2048)',2048),('Ultra (4096)',4096)]:
            a=QAction(label,self);a.setCheckable(True);a.setChecked(size==2048);group.addAction(a);shadows.addAction(a);a.triggered.connect(lambda checked,s=size:self.view.set_quality(s))
        helpmenu=self.menuBar().addMenu('Help');about_action=QAction('About FSV-NG',self);about_action.triggered.connect(self.about);helpmenu.addAction(about_action)
        central=QWidget();outer=QVBoxLayout(central);outer.setContentsMargins(10,9,10,7)
        pathbar=QHBoxLayout();pathbar.addWidget(QLabel('LOCATION'));self.path=QLineEdit();self.path.setPlaceholderText('/path or sftp://user@host/path');self.path.returnPressed.connect(lambda:self.start_scan(self.path.text()));pathbar.addWidget(self.path,1);go=QPushButton('Go');go.clicked.connect(lambda:self.start_scan(self.path.text()));pathbar.addWidget(go);outer.addLayout(pathbar)
        split=QSplitter(Qt.Orientation.Horizontal);outer.addWidget(split,1);sidebar=QWidget();sv=QVBoxLayout(sidebar);sv.setContentsMargins(0,0,7,0)
        head=QLabel('DIRECTORY CONTENTS');head.setStyleSheet('font-weight:700;color:#89b7ca;letter-spacing:1px;');sv.addWidget(head)
        self.filter=QLineEdit();self.filter.setPlaceholderText('Filter names in this directory…');self.filter.textChanged.connect(self.populate);sv.addWidget(self.filter)
        self.list=QTreeWidget();self.list.setHeaderLabels(['Name','Size','Kind']);self.list.setRootIsDecorated(False);self.list.setAlternatingRowColors(True);self.list.setUniformRowHeights(True);self.list.setSelectionMode(QAbstractItemView.SelectionMode.SingleSelection);self.list.itemSelectionChanged.connect(self.list_selected);self.list.itemDoubleClicked.connect(lambda it,col:self.activate(it.node));self.list.setSortingEnabled(True);self.list.sortItems(1,Qt.SortOrder.DescendingOrder);self.list.setColumnWidth(0,180);self.list.setColumnWidth(1,92);sv.addWidget(self.list,1)
        self.summary=QLabel('No directory loaded');self.summary.setWordWrap(True);sv.addWidget(self.summary)
        split.addWidget(sidebar);split.addWidget(self.view)
        inspector=QWidget();iv=QVBoxLayout(inspector);iv.setContentsMargins(9,0,0,0);title=QLabel('INSPECTOR');title.setStyleSheet('font-weight:700;color:#89b7ca;');iv.addWidget(title)
        self.details=QLabel('Select a block or a file.');self.details.setWordWrap(True);self.details.setTextFormat(Qt.TextFormat.PlainText);self.details.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse);self.details.setAlignment(Qt.AlignmentFlag.AlignTop);iv.addWidget(self.details)
        self.thumbnail=QLabel();self.thumbnail.setAlignment(Qt.AlignmentFlag.AlignCenter);self.thumbnail.hide();iv.addWidget(self.thumbnail)
        self.open_btn=QPushButton('Open selected');self.open_btn.clicked.connect(lambda:self.activate(self.selection));iv.addWidget(self.open_btn);self.preview_btn=QPushButton('Preview selected');self.preview_btn.clicked.connect(self.preview_selected);iv.addWidget(self.preview_btn);self.focus_btn=QPushButton('Zoom to selected');self.focus_btn.clicked.connect(lambda:self.view.focus_node(self.selection));iv.addWidget(self.focus_btn);copy=QPushButton('Copy path');copy.clicked.connect(lambda:QApplication.clipboard().setText(display(self.selection.path)) if self.selection else None);iv.addWidget(copy)
        legend=QLabel('COLOR GUIDE');legend.setStyleSheet('font-weight:700;color:#89b7ca;margin-top:20px;');iv.addWidget(legend);self.legend=QLabel();self.legend.setWordWrap(True);iv.addWidget(self.legend);iv.addStretch(1);split.addWidget(inspector);split.setSizes([300,850,250]);split.setStretchFactor(1,1);sidebar.setMinimumWidth(235);inspector.setMinimumWidth(205)
        self.setCentralWidget(central)
        self.activity_dock=QDockWidget('Filesystem activity (snapshot changes)',self);self.activity_view=QPlainTextEdit();self.activity_view.setReadOnly(True);self.activity_view.document().setMaximumBlockCount(500);self.activity_view.setMaximumHeight(145);self.activity_dock.setWidget(self.activity_view);self.addDockWidget(Qt.DockWidgetArea.BottomDockWidgetArea,self.activity_dock);viewmenu.addAction(self.activity_dock.toggleViewAction())
        self.watcher=QFileSystemWatcher(self);self.watcher.directoryChanged.connect(self.watch_event);self.watcher.fileChanged.connect(self.watch_event)
        self.debounce=QTimer(self);self.debounce.setSingleShot(True);self.debounce.setInterval(1200);self.debounce.timeout.connect(self.live_refresh)
        self.poll=QTimer(self);self.poll.setInterval(30000);self.poll.timeout.connect(self.live_refresh)
        self.thumb_timer=QTimer(self);self.thumb_timer.setSingleShot(True);self.thumb_timer.setInterval(220);self.thumb_timer.timeout.connect(self.load_thumbnail);self.thumb_delivery=Delivery();self.thumb_delivery.ready.connect(self.thumbnail_ready);self.thumb_busy=False
        self.fade=QTimer(self);self.fade.setSingleShot(True);self.fade.setInterval(8000);self.fade.timeout.connect(self.clear_recent)
        if self.live_action.isChecked():self.poll.start()
        self.progress=QProgressBar();self.progress.setMaximumWidth(200);self.progress.hide();self.cancel_btn=QPushButton('Cancel scan');self.cancel_btn.clicked.connect(self.cancel);self.cancel_btn.hide();self.statusBar().addPermanentWidget(self.progress);self.statusBar().addPermanentWidget(self.cancel_btn);self.update_actions();self.update_legend();QTimer.singleShot(0,lambda:self.start_scan(path))
    def about(self):QMessageBox.about(self,'About FSV-NG',f'FSV-NG {__version__}\nIndependent, read-only reimplementation inspired by Daniel Richard G.’s fsv.\nQt 6 / OpenGL 3.3 / Python.\nLicensed under GNU GPL version 3.')
    def toggle_labels(self,on):self.view.labels=on;self.view.update()
    def gl_failed(self,msg):
        self.statusBar().showMessage(msg);print(msg,file=sys.stderr)
        if self.smoke:QTimer.singleShot(0,lambda:QApplication.instance().exit(2))
    def update_actions(self):
        self.back_action.setEnabled(bool(self.history));self.up_action.setEnabled(bool(self.focus and parent(self.focus.path)!=self.focus.path));self.open_btn.setEnabled(bool(self.selection));self.focus_btn.setEnabled(bool(self.selection));self.preview_btn.setEnabled(bool(self.selection and self.selection.kind=='file'))
    def choose(self):
        p=QFileDialog.getExistingDirectory(self,'Choose a filesystem root',display(self.focus.path) if self.focus and not is_remote(self.focus.path) else os.path.expanduser('~'))
        if p:self.start_scan(p)
    def remote_dialog(self):
        address,ok=QInputDialog.getText(self,'Connect to Linux device','SSH address (username@host or username@host:port):')
        if not ok or not address.strip():return
        directory,ok=QInputDialog.getText(self,'Remote directory','Absolute remote path:',text='/')
        if not ok:return
        try:
            if not directory.startswith('/'):raise ValueError('Remote path must be absolute.')
            r=parse('sftp://'+address.strip()+'/');self.start_scan(Remote(r.host,r.user,r.port,directory).uri())
        except ValueError as e:QMessageBox.warning(self,'Invalid address',str(e))
    def preview_selected(self):
        if not self.selection or self.selection.kind!='file':return
        if self.preview_dialog and self.preview_dialog.isVisible():return
        self.view.release_look();self.preview_dialog=PreviewDialog(self.selection,self);self.preview_dialog.finished.connect(self.preview_closed);self.preview_dialog.show()
    def preview_closed(self,_):
        dialog=self.preview_dialog;self.preview_dialog=None
        if dialog:dialog.deleteLater()
    def load_thumbnail(self):
        n=self.selection
        if self.thumb_busy or not n or n.kind!='file' or is_remote(n.path) or category(n.name)!='image':return
        self.thumb_busy=True;delivery=self.thumb_delivery
        def work():
            try:
                _,data,_=load(n.path,n.name);img,_=decode_image(data,190,120)
            except Exception:img=None
            delivery.ready.emit((n,img))
        threading.Thread(target=work,daemon=True).start()
    def thumbnail_ready(self,result):
        n,img=result;self.thumb_busy=False
        if self.selection is n:
            if img is not None:self.thumbnail.setPixmap(QPixmap.fromImage(img));self.thumbnail.show()
        else:self.thumb_timer.start()
    def toggle_live(self,on):
        if not hasattr(self,'poll'):return
        if on:self.poll.start();self.watch_focus()
        else:self.poll.stop();self.debounce.stop();self.clear_watches()
    def clear_watches(self):
        paths=self.watcher.directories()+self.watcher.files()
        if paths:self.watcher.removePaths(paths)
    def watch_focus(self):
        self.clear_watches()
        if not self.live_action.isChecked() or not self.focus or is_remote(self.focus.path):return
        nodes=list(index(self.focus).values());dirs=[n.path for n in nodes if n.kind=='dir' and not n.issue][:1024]
        files=[n.path for n in nodes if n.kind=='file'][:max(0,2048-len(dirs))]
        if dirs or files:self.watcher.addPaths(dirs+files)
    def watch_event(self,_):
        # Do not indefinitely postpone refresh on a constantly busy directory.
        if self.live_action.isChecked() and not self.debounce.isActive():self.debounce.start()
    def live_refresh(self):
        if not self.live_action.isChecked() or not self.focus or self.closing:return
        if self.thread:return
        self.start_scan(self.focus.path,remember=False,refresh=True)
    def clear_recent(self):
        if self.recent:self.recent={};self.relayout(preserve=True)
    def rescan(self):self.start_scan(self.focus.path if self.focus else self.path.text(),remember=False,refresh=bool(self.focus))
    def cancel(self):
        self.pending=None
        if self.worker:self.worker.stop.set();self.statusBar().showMessage('Cancelling scan…')
    def start_scan(self,p,remember=True,refresh=False):
        if not p:return
        try:p=normalize(p)
        except ValueError as e:QMessageBox.warning(self,'Invalid location',str(e));return
        if self.thread:
            self.pending=(p,remember,refresh);self.worker.stop.set();return
        self.refreshing=refresh;self.scan_remember=remember;self.scan_path=p;self.path.setText(display(p));self.progress.setRange(0,0);self.progress.show();self.cancel_btn.show();self.statusBar().showMessage(f'Scanning {display(p)}…')
        self.thread=QThread();self.worker=Worker(p,self.limit,self.cross);self.worker.moveToThread(self.thread);self.thread.started.connect(self.worker.run);self.worker.progress.connect(self.on_progress);self.worker.done.connect(self.on_done);self.worker.error.connect(self.on_error);self.worker.finished.connect(self.thread.quit);self.worker.finished.connect(self.worker.deleteLater);self.thread.finished.connect(self.thread_done);self.thread.finished.connect(self.thread.deleteLater);self.thread.start()
    def on_progress(self,n):self.statusBar().showMessage(f'Scanning… {n:,} entries discovered')
    def on_error(self,e):
        self.statusBar().showMessage(e)
        if self.smoke:QApplication.instance().exit(3)
        elif self.refreshing:self.activity_view.appendPlainText('Refresh failed: '+e+' (previous snapshot retained)')
        else:QMessageBox.warning(self,'Cannot scan directory',e)
        if self.focus:self.path.setText(display(self.focus.path))
    def thread_done(self):
        self.thread=None;self.worker=None;self.progress.hide();self.cancel_btn.hide()
        if self.closing:self.close();return
        if self.pending:
            p,r,f=self.pending;self.pending=None;self.start_scan(p,r,f)
        elif self.focus:self.path.setText(display(self.focus.path));self.report()
    def on_done(self,result):
        if self.closing or self.pending:return
        if self.refreshing and self.focus and self.focus.path==result.root.path:
            delta=changes(self.focus,result.root)
            if delta or signature(self.focus)!=signature(result.root) or self.result.errors!=result.errors:
                selected=self.selection.path if self.selection else None;self.result=result;self.focus=result.root
                self.selection=index(self.focus).get(selected,self.focus)
                stamp=datetime.datetime.now().strftime('%H:%M:%S')
                for change in delta[:200]:
                    self.activity_view.appendPlainText(f'{stamp}  {change.kind:8}  {display(change.path)}')
                if len(delta)>200:self.activity_view.appendPlainText(f'{stamp}  … {len(delta)-200} additional changes')
                self.recent={c.path:c.kind for c in delta if c.kind!='Deleted'};self.fade.start();self.relayout(preserve=True,live=True);self.select(self.selection)
            self.watch_focus();return
        if self.scan_remember and self.focus and self.focus.path!=result.root.path:self.history.append((self.result,self.focus))
        self.result=result;self.set_focus(result.root,remember=False)
        if self.smoke:QTimer.singleShot(650,self.smoke_tree)
    def smoke_check(self,mode):
        if self.view.err or not self.view.ctx or not self.view.scene or not self.view.scene.boxes or not self.view.mesh or not self.view.groundmesh or not self.view.shadow_fbo:
            QApplication.instance().exit(2);return False
        self.view.makeCurrent();print(f'OpenGL smoke test {mode}: {self.view.ctx.info.get("GL_RENDERER")} / {len(self.view.scene.boxes)} boxes / shadows {self.view.shadow_fbo.size}');self.view.doneCurrent();return True
    def smoke_tree(self):
        if not self.smoke_check('MapV'):return
        self.mode.setCurrentIndex(1);QTimer.singleShot(650,self.smoke_finish)
    def smoke_finish(self):
        if not self.smoke_check('TreeV'):return
        self.view.set_navigation('walk');QTimer.singleShot(400,self.smoke_walk)
    def smoke_walk(self):
        if not self.smoke_check('Walk'):return
        self.view.set_navigation('fly');QTimer.singleShot(400,self.smoke_fly)
    def smoke_fly(self):
        if not self.smoke_check('Fly'):return
        self.view.set_navigation('orbit');QTimer.singleShot(400,self.smoke_orbit)
    def smoke_orbit(self):
        if self.smoke_check('Return to orbit'):QApplication.instance().quit()
    def back(self):
        if self.thread or not self.history:return
        self.result,n=self.history.pop();self.set_focus(n,remember=False)
    def parent_dir(self):
        if not self.focus:return
        p=parent(self.focus.path)
        if p==self.focus.path:return
        if self.result and (p.startswith(self.result.root.path.rstrip('/')+'/') or p==self.result.root.path):
            stack=[self.result.root]
            while stack:
                n=stack.pop()
                if n.path==p:self.set_focus(n);return
                stack.extend(c for c in n.children if c.kind=='dir' and (p==c.path or p.startswith(c.path.rstrip('/')+'/')))
        self.start_scan(p)
    def set_focus(self,n,remember=True):
        if remember and self.focus and self.focus is not n:self.history.append((self.result,self.focus))
        # Retain a bounded history of snapshots to cap memory use.
        self.history=self.history[-12:];self.recent={};self.fade.stop();self.focus=n;self.selection=None;self.path.setText(display(n.path));self.filter.blockSignals(True);self.filter.clear();self.filter.blockSignals(False);self.relayout();self.select(n);self.report();self.update_actions();self.watch_focus()
    def populate(self):
        if not self.focus:return
        q=self.filter.text().casefold();self.list.blockSignals(True);self.list.setSortingEnabled(False);self.list.clear();self.rows={}
        matched=[n for n in self.focus.children if q in display(n.name).casefold()]
        entries=[]
        for n in matched[:10000]:
            it=Entry(n);c=color(n,self.scheme.currentText().lower());it.setForeground(0,QBrush(QColor.fromRgbF(*c)));self.rows[n.path]=it;entries.append(it)
        self.list.addTopLevelItems(entries);self.list.setSortingEnabled(True);self.list.blockSignals(False);self.summary.setText(f'{len(matched):,} matching / {len(self.focus.children):,} direct entries'+(' • first 10,000 shown; filter to find more' if len(matched)>10000 else ''))
    def list_selected(self):
        items=self.list.selectedItems()
        if items:self.select(items[0].node,from_list=True)
    def select(self,n,from_list=False):
        self.selection=n;self.view.set_selected(n);self.thumbnail.clear();self.thumbnail.hide();self.thumb_timer.start()
        if not from_list:
            self.list.blockSignals(True);self.list.clearSelection();it=self.rows.get(n.path) if n else None
            if it:self.list.setCurrentItem(it);self.list.scrollToItem(it)
            self.list.blockSignals(False)
        if n:
            try:mtime=datetime.datetime.fromtimestamp(n.mtime).strftime('%Y-%m-%d %H:%M') if n.mtime else 'Unknown'
            except (ValueError,OSError,OverflowError):mtime='Unknown'
            self.details.setText(f'{display(n.name)}\n\n{display(n.path)}\n\nType: {n.kind}\nLogical size: {"≥ " if n.partial else ""}{human(n.total)}\nBytes: {n.total:,}\nEntries (incl. self): {n.count:,}\nModified: {mtime}'+(f'\n\n{display(n.issue)}' if n.issue else '')+ ('\n\nPartial scan; totals are lower bounds.' if n.partial else ''))
        else:self.details.setText('Select a block or a file.')
        self.update_actions()
    def activate(self,n):
        if not n:return
        if n.kind=='dir':
            if n.issue:self.start_scan(n.path)
            else:self.set_focus(n)
        elif n.kind=='file':
            if is_remote(n.path):self.select(n);self.preview_selected();return
            if QMessageBox.question(self,'Open file?',f'Open {display(n.name)} in the default application?')==QMessageBox.StandardButton.Yes:
                if not QDesktopServices.openUrl(QUrl.fromLocalFile(n.path)):QMessageBox.warning(self,'Open failed','No application could open the selected file.')
        elif n.kind=='link':QMessageBox.information(self,'Symbolic link','Links are not followed automatically. Use the location bar to explicitly open a target directory.')
        else:QMessageBox.information(self,'Special entry','Special or inaccessible filesystem entries cannot be opened here.')
    def set_height_scaling(self,scaling):
        if scaling not in self.height_actions or scaling==self.height_scaling:return
        self.height_scaling=scaling;self.height_actions[scaling].setChecked(True);self.relayout()
    def relayout(self,*args,preserve=False,live=False):
        self.update_legend()
        if not self.focus:return
        s=layout(self.focus,'map' if self.mode.currentIndex()==0 else 'tree',self.depth.value(),self.scheme.currentText().lower(),height_scaling=self.height_scaling);
        for b in s.boxes:
            if b.node.path in self.recent:b.color=(.30,1.,.48) if self.recent[b.node.path]=='Created' else (1.,.67,.20)
        self.view.set_scene(s,fit=not preserve,live=live);self.view.set_selected(self.selection);self.populate();self.report()
    def update_legend(self):
        mode=self.scheme.currentText()
        self.legend.setText('<span style="color:#429dc2">■</span> Directory<br><span style="color:#c66ef0">■</span> Symlink<br>'+({'Type':'<span style="color:#52c7a8">■</span> Image<br><span style="color:#c76bab">■</span> Audio/video<br><span style="color:#f2a142">■</span> Archive<br><span style="color:#59b2f5">■</span> Code/config<br><span style="color:#d4d063">■</span> Document<br><span style="color:#8fa3c2">■</span> Other','Size':'Blue → red: small → large files','Age':'Green → blue: newer → older files'}[mode])+'<br><br>MapV: area indicates logical size (small-file floor).<br>'+('Both modes: taller files are larger (log scale); directory platforms use a shallower size scale.' if self.height_scaling=='size' else 'Both modes: uniform block height.'))
    def report(self):
        if not self.focus or not self.result:return
        n=self.focus;s=self.view.scene;r=self.result
        self.statusBar().showMessage(f'{n.count:,} entries • {"≥ " if n.partial else ""}{human(n.total)} • {len(s.boxes) if s else 0:,} blocks'+(' • view capped' if s and s.omitted else '')+f' • {r.errors} scan errors • '+('SFTP: mount boundaries unknown' if is_remote(n.path) else f'{r.skipped} mount boundaries')+(' • scan limit reached' if r.limited else ''))
    def closeEvent(self,e):
        if self.thread:self.closing=True;self.cancel();e.ignore();return
        self.poll.stop();self.debounce.stop();self.clear_watches();
        if self.preview_dialog:self.preview_dialog.close()
        e.accept()

def main():
    p=argparse.ArgumentParser(description='FSV-NG: 3D filesystem visualizer');p.add_argument('path',nargs='?',default=os.path.expanduser('~'));p.add_argument('--limit',type=int,default=100000);p.add_argument('--cross-mounts',action='store_true');p.add_argument('--smoke-test',action='store_true');p.add_argument('--version',action='version',version=__version__);args=p.parse_args()
    if args.limit<1:p.error('--limit must be positive')
    fmt=QSurfaceFormat();fmt.setRenderableType(QSurfaceFormat.RenderableType.OpenGL);fmt.setVersion(3,3);fmt.setProfile(QSurfaceFormat.OpenGLContextProfile.CoreProfile);fmt.setDepthBufferSize(24);fmt.setStencilBufferSize(8);fmt.setSwapInterval(1);QSurfaceFormat.setDefaultFormat(fmt)
    app=QApplication([sys.argv[0]]);app.setApplicationName('FSV-NG');app.setStyle('Fusion');app.setStyleSheet(STYLE)
    w=Window(args.path,args.limit,args.cross_mounts,args.smoke_test);w.show()
    if args.smoke_test:QTimer.singleShot(20000,lambda:app.exit(4))
    return app.exec()
