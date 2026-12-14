"""Instanced OpenGL scene, cached directional shadows and interactive overview."""
import math, time
import numpy as np
from .model import camera, pick
from .live import transition_boxes
from .explore import Terrain, direction, look_angles, perspective, movement, PITCH_LIMIT
from .visual import LIGHT, bounds, ground_bounds, light_matrix, overview_frame, overview_point, overview_world, interpolate
from PyQt6.QtCore import Qt, pyqtSignal, QPointF, QRectF, QTimer
from PyQt6.QtGui import QPainter, QColor, QFont, QImage, QPolygonF, QPen, QCursor, QGuiApplication
from PyQt6.QtOpenGLWidgets import QOpenGLWidget
import moderngl as gl

VERT = """#version 330
in vec3 pos; in vec3 normal; in vec3 center; in vec3 extent; in vec3 tint; in float chosen;
uniform mat4 mvp;
out vec3 rgb; out vec3 norm; out vec3 local; out vec3 world; out float selected;
void main(){ world=center+pos*extent; gl_Position=mvp*vec4(world,1.0); rgb=tint; norm=normal; local=pos; selected=chosen; }
"""
SHADOW = """
uniform sampler2D shadow_tex;
uniform mat4 light_mvp;
uniform bool shadows;
uniform vec3 light_dir;
float visibility(vec3 world, vec3 normal){
 if(!shadows) return 1.0;
 vec3 q=(light_mvp*vec4(world,1.0)).xyz*.5+.5;
 if(any(lessThan(q,vec3(0)))||any(greaterThan(q,vec3(1)))) return 1.0;
 float bias=max(.00010,.00065*(1.0-max(dot(normal,light_dir),0.0)));
 vec2 texel=1.0/vec2(textureSize(shadow_tex,0)); float v=0.0;
 for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++){
  vec2 uv=q.xy+vec2(x,y)*texel;
  v+= (q.z-bias<=texture(shadow_tex,uv).r)?1.0:0.0;
 }
 return v/9.0;
}
uniform vec3 eye;
uniform float fog_scale;
vec3 haze(vec3 c,vec3 world){
 float fog=1.0-exp(-pow(length(eye-world)/max(fog_scale,1.0),2.0)*.045);
 return mix(c,vec3(.055,.085,.13),min(fog,.78));
}
"""
FRAG = """#version 330
in vec3 rgb; in vec3 norm; in vec3 local; in vec3 world; in float selected; out vec4 frag;
"""+SHADOW+"""
void main(){
 vec3 n=normalize(norm), v=normalize(eye-world), h=normalize(light_dir+v);
 float diff=max(0.0,dot(n,light_dir)); float vis=visibility(world,n);
 float sky=.37+.16*n.y;
 vec3 c=rgb*(sky+diff*vis*.66)+vec3(.14,.19,.24)*pow(max(dot(n,h),0.0),26.0)*diff*vis;
 vec3 a=abs(local); float edge=min(max(a.x,a.y),min(max(a.x,a.z),max(a.y,a.z)));
 float border=smoothstep(.465,.497,edge); c=mix(c,c*.62,border*.60);
 c=mix(c,vec3(1.0,.79,.28),selected*(.30+border*.60));
 frag=vec4(haze(c,world),1.0);
}"""
DEPTH_VERT="""#version 330
in vec3 pos; in vec3 center; in vec3 extent; uniform mat4 light_mvp;
void main(){gl_Position=light_mvp*vec4(center+pos*extent,1.0);}"""
DEPTH_FRAG="""#version 330
void main(){}"""
GROUND_VERT="""#version 330
in vec3 pos; uniform mat4 mvp; out vec3 world;
void main(){ world=pos; gl_Position=mvp*vec4(pos,1.0); }"""
GROUND_FRAG="""#version 330
in vec3 world; out vec4 frag; uniform float grid_step;
"""+SHADOW+"""
void main(){
 vec2 p=world.xz/grid_step; vec2 width=max(fwidth(p),vec2(.00001));
 vec2 line=abs(fract(p-.5)-.5)/width;
 float g=(1.0-min(min(line.x,line.y),1.0))*(1.0-smoothstep(.2,1.0,max(width.x,width.y)));
 vec2 big=p/5.0; vec2 bw=max(fwidth(big),vec2(.00001)); vec2 major=abs(fract(big-.5)-.5)/bw;
 float m=(1.0-min(min(major.x,major.y),1.0))*(1.0-smoothstep(.2,1.0,max(bw.x,bw.y)));
 vec3 c=vec3(.09,.13,.18)+vec3(.055,.095,.12)*g+vec3(.075,.12,.15)*m;
 c*=.55+.45*visibility(world,vec3(0,1,0)); frag=vec4(haze(c,world),1.0);
}"""
LINE_VERT="""#version 330
in vec3 pos; uniform mat4 mvp; void main(){gl_Position=mvp*vec4(pos,1.0);}"""
LINE_FRAG="""#version 330
out vec4 frag; void main(){frag=vec4(.32,.65,.74,1.0);}"""

def cube():
    faces=[((1,0,0),[(.5,-.5,-.5),(.5,.5,-.5),(.5,.5,.5),(.5,-.5,.5)]),((-1,0,0),[(-.5,-.5,.5),(-.5,.5,.5),(-.5,.5,-.5),(-.5,-.5,-.5)]),((0,1,0),[(-.5,.5,-.5),(-.5,.5,.5),(.5,.5,.5),(.5,.5,-.5)]),((0,-1,0),[(-.5,-.5,.5),(-.5,-.5,-.5),(.5,-.5,-.5),(.5,-.5,.5)]),((0,0,1),[(.5,-.5,.5),(.5,.5,.5),(-.5,.5,.5),(-.5,-.5,.5)]),((0,0,-1),[(-.5,-.5,-.5),(-.5,.5,-.5),(.5,.5,-.5),(.5,-.5,-.5)])]
    return np.array([(*verts[i],*n) for n,verts in faces for i in (0,1,2,0,2,3)],dtype='f4')

class View(QOpenGLWidget):
    selected=pyqtSignal(object); activated=pyqtSignal(object); failed=pyqtSignal(str)
    warning=pyqtSignal(str); navigation_changed=pyqtSignal(str)
    def __init__(self):
        super().__init__(); self.setMinimumSize(480,360); self.setFocusPolicy(Qt.FocusPolicy.StrongFocus)
        self.scene=None; self.selection=None; self.target=np.zeros(3); self.distance=65.; self.yaw=.62; self.pitch=.85
        self.labels=True; self.minimap=True; self.animate=True; self.shadow_quality=2048; self.ground=True
        self.dirty=True; self.shadow_dirty=True; self.ctx=None; self.err=''; self.last=None; self.down=None; self.dragged=False; self.map_drag=False
        self.fbo=None; self.fbo_id=None; self.mesh=None; self.lines=None; self.shadow_fbo=None; self.shadow_tex=None; self.shadow_size=0
        self.lo,self.hi=bounds([]); self.map_image=None; self.map_frame=None
        self.mouse_look=False; self.nav="orbit"; self.eye=np.zeros(3); self.heading=0.; self.elevation=0.; self.speed=1.; self.keys=set(); self.terrain=Terrain([]); self.last_tick=time.monotonic(); self.saved_orbit=None
        self.walk_timer=QTimer(self); self.walk_timer.setTimerType(Qt.TimerType.PreciseTimer); self.walk_timer.setInterval(16); self.walk_timer.timeout.connect(self.explore_tick)
        self.scene_motion=None; self.scene_timer=QTimer(self); self.scene_timer.setInterval(33); self.scene_timer.timeout.connect(self.scene_tick)
        self.transition=None; self.timer=QTimer(self); self.timer.setTimerType(Qt.TimerType.PreciseTimer); self.timer.setInterval(16); self.timer.timeout.connect(self.tick)
    def initializeGL(self):
        try:
            self.ctx=gl.create_context(require=330)
            self.program=self.ctx.program(vertex_shader=VERT,fragment_shader=FRAG)
            self.depthprog=self.ctx.program(vertex_shader=DEPTH_VERT,fragment_shader=DEPTH_FRAG)
            self.groundprog=self.ctx.program(vertex_shader=GROUND_VERT,fragment_shader=GROUND_FRAG)
            self.lineprog=self.ctx.program(vertex_shader=LINE_VERT,fragment_shader=LINE_FRAG)
            self.base=self.ctx.buffer(cube().tobytes()); self.dirty=True; self.shadow_dirty=True; self.fbo=None; self.fbo_id=None
            self.mesh=self.lines=self.shadow_fbo=self.shadow_tex=None; self.shadow_size=0
            for k in ('instances','depthmesh','linebuf','groundbuf','groundmesh'):setattr(self,k,None)
            # Always provide a complete sampler, even when shadows are disabled.
            self.fallback=self.ctx.texture((1,1),1,np.array([1.],dtype='f4').tobytes(),dtype='f4')
        except Exception as e:
            self.err=f'OpenGL initialization failed: {e}'; self.failed.emit(self.err)
    def resizeGL(self,w,h):self.fbo=None; self.fbo_id=None
    def set_scene(self,scene,fit=True,live=False):
        previous=self.scene
        self.scene_timer.stop();self.scene_motion=None
        if live and previous and self.nav!='walk' and self.animate and len(previous.boxes)+len(scene.boxes)<=10000:
            self.scene_motion=(previous.boxes,time.monotonic());self.scene_timer.start()
        first=self.scene is None; self.scene=scene; self.selection=None; self.dirty=True; self.shadow_dirty=True
        self.lo,self.hi=bounds(scene.boxes); self.terrain=Terrain(scene.boxes, self.lo[1]-.045); self.make_map()
        if self.nav!="orbit":
            if fit:
                self.release_look(); self.clear_keys(); self.saved_orbit=None; self.spawn_explorer()
            elif self.nav=='walk':
                self.eye=self.terrain.spawn(*self.eye[[0,2]])
        elif fit:self.fit(immediate=first)
        self.update()
    def scene_tick(self):
        if not self.scene_motion:self.scene_timer.stop();return
        if time.monotonic()-self.scene_motion[1]>=.42:
            self.scene_motion=None;self.scene_timer.stop();self.shadow_dirty=True
        self.dirty=True;self.update()
    def set_selected(self,n):
        if self.selection is not n:self.selection=n; self.dirty=True; self.update()
    def set_quality(self,size):
        self.shadow_quality=size; self.shadow_dirty=True; self.update()
    def set_animation(self,on):
        self.animate=on
        if not on and self.transition:
            self.target,self.distance,self.yaw,self.pitch=self.transition[1]; self.stop_motion(); self.update()
    def stop_motion(self):self.timer.stop(); self.transition=None
    def move_to(self,target=None,distance=None,yaw=None,pitch=None,*,immediate=False,duration=.38):
        current=(self.target.copy(),self.distance,self.yaw,self.pitch)
        end=(self.target.copy() if target is None else np.array(target,dtype=float),self.distance if distance is None else max(.15,min(1e7,distance)),self.yaw if yaw is None else yaw,self.pitch if pitch is None else max(.10,min(1.52,pitch)))
        if immediate or not self.animate:
            self.stop_motion(); self.target,self.distance,self.yaw,self.pitch=end; self.update(); return
        self.transition=(current,end,time.monotonic(),duration); self.timer.start()
    def tick(self):
        if not self.transition:self.timer.stop(); return
        start,end,begin,duration=self.transition; t=(time.monotonic()-begin)/duration
        self.target,self.distance,self.yaw,self.pitch=interpolate(start,end,t)
        if t>=1:self.target,self.distance,self.yaw,self.pitch=end; self.stop_motion()
        self.update()
    def fit(self,checked=False,*,immediate=False,reset=False):
        if self.nav!="orbit":self.set_navigation("orbit",restore=False)
        if self.scene and self.scene.boxes:
            aspect=max(self.width()/max(1,self.height()),.2)
            d=max(4.,np.linalg.norm(self.hi-self.lo)*.5/math.sin(math.radians(22.5))*1.06/max(.2,min(1.,aspect)))
            self.move_to((self.lo+self.hi)/2,d,.62 if reset else None,.85 if reset else None,immediate=immediate)
    def focus_node(self,n):
        if self.nav!="orbit":self.set_navigation("orbit")
        if self.scene:
            for b in self.scene.boxes:
                if b.node is n:
                    self.move_to(b.center,max(2.5,np.linalg.norm(b.size)*2.5)); break
    def orbit_eye(self):
        return self.target+self.distance*np.array([math.sin(self.yaw)*math.cos(self.pitch),math.sin(self.pitch),math.cos(self.yaw)*math.cos(self.pitch)])
    def camera_eye(self):return self.orbit_eye() if self.nav=="orbit" else self.eye
    def matrices(self):
        aspect=self.width()/max(1,self.height())
        if self.nav=="orbit":return camera(self.target,self.distance,self.yaw,self.pitch,aspect)
        far=max(100.,np.linalg.norm(self.hi-self.lo)*4,np.linalg.norm(self.eye-(self.lo+self.hi)/2)*3)
        return perspective(self.eye,self.heading,self.elevation,aspect,far)
    def clear_keys(self):
        self.keys.clear(); self.walk_timer.stop()
    def spawn_explorer(self):
        b=self.scene.boxes[0] if self.scene and self.scene.boxes else None
        x,z=(b.center[0],b.center[2]+b.size[2]/2+1.1) if b else (0.,2.)
        self.eye=self.terrain.spawn(x,z); self.heading=0.; self.elevation=0.
        if self.nav=="fly":self.eye[1]+=max(2.,min(20.,np.linalg.norm(self.hi-self.lo)*.12)); self.elevation=-.25
    def set_navigation(self,mode,*,restore=True):
        if mode not in ("orbit","walk","fly") or mode==self.nav:return
        if self.scene_motion:self.scene_motion=None;self.scene_timer.stop();self.dirty=True;self.shadow_dirty=True
        old=self.nav; self.release_look(); self.clear_keys(); self.stop_motion(); self.last=self.down=None; self.map_drag=False; self.dragged=False
        if old=="orbit":
            self.saved_orbit=(self.target.copy(),self.distance,self.yaw,self.pitch)
            eye=self.orbit_eye(); heading,elevation=look_angles(self.target-eye)
        self.nav=mode
        if mode=="orbit":
            if restore and self.saved_orbit is not None:
                self.target,self.distance,self.yaw,self.pitch=self.saved_orbit
            elif restore:self.fit(immediate=True,reset=True)
            self.saved_orbit=None
        elif old=="orbit":
            if mode=="fly":self.eye=eye; self.heading=heading; self.elevation=float(np.clip(elevation,-PITCH_LIMIT,PITCH_LIMIT))
            else:self.spawn_explorer()
        elif mode=="walk":
            x,z=self.eye[[0,2]]; self.eye=self.terrain.spawn(x,z)
        self.navigation_changed.emit(mode); self.setFocus(); self.update()
    def cycle_navigation(self):self.set_navigation({"orbit":"walk","walk":"fly","fly":"orbit"}[self.nav])
    def adjust_speed(self,factor):
        self.speed=float(np.clip(self.speed*factor,.125,16.)); self.update()
    def explore_tick(self):
        now=time.monotonic(); dt=min(.05,max(0.,now-self.last_tick)); self.last_tick=now
        if self.nav=="orbit" or not self.keys:self.walk_timer.stop();return
        def down(*keys):return int(any(k in self.keys for k in keys))
        K=Qt.Key
        forward=down(K.Key_W,K.Key_Up)-down(K.Key_S,K.Key_Down)
        strafe=down(K.Key_D)-down(K.Key_A)
        # E is reserved for activation; only Space/Q/Ctrl control altitude.
        vertical=down(K.Key_Space)-down(K.Key_Q,K.Key_Control)
        self.heading=(self.heading+(down(K.Key_Right)-down(K.Key_Left))*dt*1.8)%(2*math.pi)
        fly=self.nav=="fly"
        base=max(5.,np.linalg.norm(self.hi-self.lo)*.05) if fly else 2.4
        speed=min(100000. if fly else 14.,base*self.speed*(3. if down(K.Key_Shift) else 1.))
        delta=movement(self.heading,self.elevation,forward,strafe,vertical,fly)*speed*dt
        if fly:
            self.eye+=delta; self.eye[1]=max(self.terrain.floor+.08,self.eye[1])
        elif np.any(delta):self.eye=self.terrain.walk(self.eye,delta)
        self.update()
    def release_look(self):
        if self.mouse_look:
            self.mouse_look=False; self.setMouseTracking(False); self.unsetCursor(); self.update()
    def toggle_look(self):
        if self.mouse_look:self.release_look();return
        if self.nav=="orbit":return
        if QGuiApplication.platformName() not in ('xcb','windows'):
            self.warning.emit('Pointer-recentered look requires Windows or X11/XWayland; use drag-to-look on native Wayland.');return
        self.setFocus(); self.mouse_look=True; self.setMouseTracking(True); self.setCursor(Qt.CursorShape.BlankCursor)
        QCursor.setPos(self.mapToGlobal(self.rect().center())); self.update()
    def focusOutEvent(self,e):
        self.release_look(); self.clear_keys(); self.last=self.down=None; self.map_drag=False; self.dragged=False
        super().focusOutEvent(e)
    def hideEvent(self,e):
        self.release_look(); self.clear_keys(); super().hideEvent(e)
    def release(self,*keys):
        for key in keys:
            resource=getattr(self,key,None)
            if resource is not None:resource.release(); setattr(self,key,None)
    def rebuild(self):
        boxes=self.scene.boxes if self.scene else []
        if self.scene_motion:
            boxes=transition_boxes(self.scene_motion[0],boxes,(time.monotonic()-self.scene_motion[1])/.42)
        self.release('lines','linebuf','groundmesh','groundbuf')
        if boxes:
            values=np.array([(*b.center,*b.size,*b.color,float(b.node is self.selection)) for b in boxes],dtype='f4')
            self.n=len(boxes);payload=values.tobytes()
            if self.instances is not None and self.instances.size>=len(payload):self.instances.write(payload)
            else:
                self.release('mesh','depthmesh','instances')
                self.instances=self.ctx.buffer(reserve=max(len(payload),4096));self.instances.write(payload)
                self.mesh=self.ctx.vertex_array(self.program,[(self.base,'3f 3f','pos','normal'),(self.instances,'3f 3f 3f 1f /i','center','extent','tint','chosen')])
                self.depthmesh=self.ctx.vertex_array(self.depthprog,[(self.base,'3f 12x','pos'),(self.instances,'3f 3f 16x /i','center','extent')])
            a,b=ground_bounds(self.lo,self.hi); self.light_mvp=light_matrix(a,b)
            x,y,z=a; X,_,Z=b
            self.groundbuf=self.ctx.buffer(np.array([(x,y,z),(x,y,Z),(X,y,Z),(x,y,z),(X,y,Z),(X,y,z)],dtype='f4').tobytes())
            self.groundmesh=self.ctx.vertex_array(self.groundprog,[(self.groundbuf,'3f','pos')])
        else:self.release('mesh','depthmesh','instances')
        if self.scene and self.scene.lines:
            data=np.asarray(self.scene.lines,dtype='f4').reshape(-1,3); self.linebuf=self.ctx.buffer(data.tobytes()); self.lines=self.ctx.vertex_array(self.lineprog,[(self.linebuf,'3f','pos')])
        self.dirty=False
    def render_shadow(self):
        if self.shadow_size!=self.shadow_quality:
            self.release('shadow_fbo','shadow_tex'); self.shadow_size=0
            if self.shadow_quality:
                size=min(self.shadow_quality,int(self.ctx.info.get('GL_MAX_TEXTURE_SIZE',2048)))
                try:
                    self.shadow_tex=self.ctx.depth_texture((size,size)); self.shadow_tex.compare_func=''; self.shadow_tex.repeat_x=False; self.shadow_tex.repeat_y=False
                    self.shadow_tex.filter=(gl.NEAREST,gl.NEAREST); self.shadow_fbo=self.ctx.framebuffer(depth_attachment=self.shadow_tex); self.shadow_size=self.shadow_quality
                except Exception as e:
                    self.release('shadow_fbo','shadow_tex'); self.shadow_quality=0; self.warning.emit(f'Shadows disabled: {e}')
        if self.shadow_fbo and self.depthmesh:
            self.shadow_fbo.use(); self.ctx.viewport=(0,0,*self.shadow_fbo.size); self.ctx.scissor=None
            self.ctx.enable_only(gl.DEPTH_TEST); self.shadow_fbo.depth_mask=True; self.ctx.depth_func='<'; self.shadow_fbo.clear(depth=1.)
            self.depthprog['light_mvp'].write(self.light_mvp.T.astype('f4').tobytes()); self.depthmesh.render(gl.TRIANGLES,instances=self.n)
        self.shadow_dirty=False
    def uniforms(self,program,mvp,eye):
        program['mvp'].write(mvp.T.astype('f4').tobytes()); program['light_mvp'].write(self.light_mvp.T.astype('f4').tobytes())
        program['light_dir'].value=tuple(LIGHT); program['eye'].value=tuple(eye); program['fog_scale'].value=max(self.distance if self.nav=="orbit" else 0.,np.linalg.norm(self.hi-self.lo)*.35,1.)
        program['shadow_tex'].value=0; program['shadows'].value=bool(self.shadow_fbo and self.shadow_quality and not self.scene_motion)
    def paintGL(self):
        if self.err or not self.ctx:
            p=QPainter(self); p.fillRect(self.rect(),QColor('#0b1421')); p.setPen(QColor('#ffbf82')); p.drawText(self.rect(),Qt.AlignmentFlag.AlignCenter,self.err or 'OpenGL unavailable'); p.end(); return
        try:
            fid=self.defaultFramebufferObject()
            if self.fbo_id!=fid or self.fbo is None:self.fbo=self.ctx.detect_framebuffer(fid); self.fbo_id=fid
            if self.dirty:self.rebuild()
            if self.shadow_dirty and not self.scene_motion:self.render_shadow()
            self.fbo.use(); dpr=self.devicePixelRatioF(); self.ctx.viewport=(0,0,round(self.width()*dpr),round(self.height()*dpr)); self.ctx.scissor=None
            self.ctx.enable_only(gl.DEPTH_TEST); self.ctx.depth_func='<'; self.fbo.depth_mask=True; self.fbo.clear(.055,.085,.13,1.,depth=1.)
            mvp,_,_=self.matrices(); eye=self.camera_eye()
            (self.shadow_tex if self.shadow_tex is not None else self.fallback).use(location=0)
            if self.ground and self.groundmesh:
                self.uniforms(self.groundprog,mvp,eye); span=max(self.hi[0]-self.lo[0],self.hi[2]-self.lo[2],1.); self.groundprog['grid_step'].value=10.**math.floor(math.log10(span/20)); self.groundmesh.render(gl.TRIANGLES)
            if self.lines:self.lineprog['mvp'].write(mvp.T.astype('f4').tobytes()); self.lines.render(gl.LINES)
            if self.mesh:self.uniforms(self.program,mvp,eye); self.mesh.render(gl.TRIANGLES,instances=self.n)
            self.overlay(mvp)
        except Exception as e:
            self.err=f'Rendering failed: {e}'; self.failed.emit(self.err)
    def map_rect(self):return QRectF(self.width()-220,38,204,146)
    def make_map(self):
        self.map_image=QImage(204,146,QImage.Format.Format_ARGB32_Premultiplied); self.map_image.fill(QColor('#101c2b'))
        self.map_frame=overview_frame(self.lo,self.hi,204,146)
        p=QPainter(self.map_image); p.setPen(Qt.PenStyle.NoPen)
        for b in sorted(self.scene.boxes,key=lambda b:b.center[1]+b.size[1]/2):
            c=np.array(b.center)[[0,2]]; sz=np.array(b.size)[[0,2]]; xy=overview_point(c-sz/2,self.map_frame); wh=sz*self.map_frame[1]
            p.setBrush(QColor.fromRgbF(*b.color)); p.drawRect(QRectF(float(xy[0]),float(xy[1]),max(.6,float(wh[0])),max(.6,float(wh[1]))))
        p.setPen(QPen(QColor('#4ca1b9'),1))
        for a,b in self.scene.lines:
            x=overview_point([a[0],a[2]],self.map_frame); y=overview_point([b[0],b[2]],self.map_frame); p.drawLine(QPointF(*x),QPointF(*y))
        p.end()
    def draw_map(self,p):
        if not self.minimap or self.map_image is None:return
        rect=self.map_rect(); p.drawImage(rect.topLeft(),self.map_image); p.setPen(QPen(QColor('#63849a'),1)); p.setBrush(Qt.BrushStyle.NoBrush); p.drawRect(rect)
        def screen(xz):return QPointF(*overview_point(xz,self.map_frame))+rect.topLeft()
        t=screen(self.target[[0,2]]); p.save(); p.setClipRect(rect.adjusted(1,1,-1,-1))
        if self.selection and self.scene:
            b=next((b for b in self.scene.boxes if b.node is self.selection),None)
            if b:
                c=np.array(b.center)[[0,2]]; sz=np.array(b.size)[[0,2]]; a=screen(c-sz/2); z=screen(c+sz/2); p.setPen(QPen(QColor('#ffe198'),2)); p.drawRect(QRectF(a,z).normalized())
        # Camera ground projection: direction marker and target, not a claimed exact frustum.
        origin=self.camera_eye()[[0,2]]
        if self.nav!="orbit":
            look=direction(self.heading)[[0,2]]; t=screen(origin+look*max(1.,22/self.map_frame[1]))
        e=screen(origin); p.setPen(QPen(QColor('#f4faff'),1)); p.drawLine(e,t); p.drawEllipse(t,4,4)
        if rect.contains(e):p.setBrush(QColor('#f4faff')); p.drawEllipse(e,3,3)
        p.restore(); p.setPen(QColor('#c4dce9')); p.drawText(QRectF(rect.x(),rect.y()-20,rect.width(),18),Qt.AlignmentFlag.AlignLeft,'OVERVIEW  •  click to pan' if self.nav=='orbit' else 'OVERVIEW  •  click to relocate')
    def overlay(self,mvp):
        p=QPainter(self); p.setRenderHint(QPainter.RenderHint.Antialiasing); p.setFont(QFont('Sans Serif',9)); p.setPen(QColor('#aec3d2'))
        p.drawText(16,24,'FSV-NG   /   '+self.nav.upper()); p.setPen(QColor('#8298ad'))
        if self.nav=="orbit":p.drawText(16,self.height()-14,'Drag: orbit  •  Wheel: zoom  •  V: explore')
        else:
            p.drawText(16,self.height()-34,f'WASD: move  •  L: {"release look" if self.mouse_look else "mouse-look"}  •  E: open  •  {self.speed:g}× speed')
            p.drawText(16,self.height()-14,'Space/Q: altitude  •  Shift: boost  •  Wheel: speed  •  Esc: release / orbit' if self.nav=='fly' else 'Shift: boost  •  Wheel: speed  •  Esc: release / orbit')
            x,y=self.width()/2,self.height()/2; p.setPen(QPen(QColor('#f3f7fc'),1.5))
            for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
                p.drawLine(QPointF(x+dx*4,y+dy*4),QPointF(x+dx*11,y+dy*11))
        if self.scene and self.scene.boxes:
            candidates=[b for b in self.scene.boxes if b.node is self.selection or (self.labels and b.node.kind=='dir')]
            candidates.sort(key=lambda b:(b.node is not self.selection,-b.node.total)); occupied=[self.map_rect().adjusted(-3,-22,3,3)] if self.minimap else []
            for b in candidates[:90]:
                q=mvp@np.array([b.center[0],b.center[1]+b.size[1]/2+.12,b.center[2],1.])
                if q[3]<=0:continue
                q=q[:3]/q[3]; x=(q[0]+1)*self.width()/2; y=(1-q[1])*self.height()/2
                if abs(q[0])>.95 or abs(q[1])>.9 or abs(q[2])>1:continue
                name=b.node.name.encode('utf-8','replace').decode('utf-8'); name=name if len(name)<36 else name[:33]+'…'; w=p.fontMetrics().horizontalAdvance(name)+12
                rect=QRectF(x-w/2,y-21,w,19)
                if any(rect.intersects(r) for r in occupied):continue
                occupied.append(rect); p.setPen(Qt.PenStyle.NoPen); p.setBrush(QColor(9,19,31,220)); p.drawRoundedRect(rect,4,4); p.setPen(QColor('#ffe198' if b.node is self.selection else '#cce4ee')); p.drawText(rect,Qt.AlignmentFlag.AlignCenter,name)
        self.draw_map(p); p.end()
    def map_pan(self,pos,immediate=False):
        if not self.map_frame:return
        rect=self.map_rect(); v=pos-rect.topLeft(); x,z=overview_world([v.x(),v.y()],self.map_frame)
        x=float(np.clip(x,self.lo[0],self.hi[0])); z=float(np.clip(z,self.lo[2],self.hi[2]))
        if self.nav!="orbit":
            eye=self.terrain.spawn(x,z)
            if self.nav=="fly":eye[1]=max(eye[1],self.eye[1])
            self.eye=eye; self.update(); return
        target=self.target.copy(); target[0]=x; target[2]=z; self.move_to(target,immediate=immediate,duration=.25)
    def mousePressEvent(self,e):
        self.setFocus(); self.stop_motion();
        if self.mouse_look:
            if e.button()==Qt.MouseButton.LeftButton:
                n=self.hit();self.set_selected(n);self.selected.emit(n)
            return
        self.last=e.position(); self.down=e.position(); self.dragged=False
        self.map_drag=bool(self.minimap and self.map_image is not None and self.map_rect().contains(e.position()))
        if self.map_drag and e.button()==Qt.MouseButton.LeftButton:self.map_pan(e.position())
    def mouseMoveEvent(self,e):
        if self.mouse_look:
            c=self.rect().center(); delta=e.position()-QPointF(c)
            if abs(delta.x())+abs(delta.y())>0.5:
                self.heading=(self.heading+delta.x()*.005)%(2*math.pi);self.elevation=float(np.clip(self.elevation-delta.y()*.005,-PITCH_LIMIT,PITCH_LIMIT));QCursor.setPos(self.mapToGlobal(c));self.update()
            return
        if self.last is None:return
        delta=e.position()-self.last; self.last=e.position()
        if (e.position()-self.down).manhattanLength()>4:self.dragged=True
        if not self.dragged:return
        if self.map_drag:
            if e.buttons() & Qt.MouseButton.LeftButton:self.map_pan(e.position(),immediate=True)
            return
        if self.nav!="orbit":
            if e.buttons() & (Qt.MouseButton.LeftButton|Qt.MouseButton.RightButton|Qt.MouseButton.MiddleButton):
                self.heading=(self.heading+delta.x()*.005)%(2*math.pi); self.elevation=float(np.clip(self.elevation-delta.y()*.005,-PITCH_LIMIT,PITCH_LIMIT)); self.update()
            return
        if e.buttons() & Qt.MouseButton.LeftButton:
            self.yaw-=delta.x()*.007; self.pitch=max(.10,min(1.52,self.pitch+delta.y()*.007))
        elif e.buttons() & (Qt.MouseButton.RightButton|Qt.MouseButton.MiddleButton):
            _,r,u=self.matrices(); scale=2*self.distance*math.tan(math.radians(22.5))/max(1,self.height()); self.target+=(-delta.x()*r+delta.y()*u)*scale
        self.update()
    def hit(self,e=None):
        if self.scene_motion:
            self.scene_motion=None;self.scene_timer.stop();self.dirty=True;self.shadow_dirty=True;self.update()
        if self.scene:
            x,y=(self.width()/2,self.height()/2) if e is None else (e.position().x(),e.position().y())
            return pick(self.scene.boxes,self.matrices()[0],x,y,max(1,self.width()),max(1,self.height()))
    def mouseReleaseEvent(self,e):
        if self.mouse_look:return
        if not self.map_drag and not self.dragged and e.button()==Qt.MouseButton.LeftButton:
            n=self.hit(e); self.set_selected(n); self.selected.emit(n)
        self.last=None; self.map_drag=False
    def mouseDoubleClickEvent(self,e):
        if self.mouse_look:return
        if e.button()==Qt.MouseButton.LeftButton and not (self.minimap and self.map_image is not None and self.map_rect().contains(e.position())):
            n=self.hit(e)
            if n:self.activated.emit(n)
    def zoom(self,factor):
        if self.nav!="orbit":self.adjust_speed(1/factor);return
        end=self.transition[1] if self.transition else (self.target,self.distance,self.yaw,self.pitch)
        self.move_to(end[0],end[1]*factor,end[2],end[3],duration=.22)
    def wheelEvent(self,e):
        delta=e.angleDelta().y() or e.pixelDelta().y()*3
        if delta:self.zoom(math.exp(-max(-1200,min(1200,delta))/120*.15))
    def keyPressEvent(self,e):
        k=e.key(); K=Qt.Key
        if k==K.Key_V and not e.isAutoRepeat():self.cycle_navigation();return
        if self.nav!="orbit":
            if k==K.Key_Escape:
                if self.mouse_look:self.release_look();self.clear_keys()
                else:self.set_navigation("orbit")
                return
            if k==K.Key_L and not e.isAutoRepeat():self.toggle_look();return
            if k==K.Key_Home:self.spawn_explorer();self.update();return
            if k==K.Key_E and not e.isAutoRepeat():
                n=self.hit(); self.set_selected(n); self.selected.emit(n)
                if n:self.activated.emit(n)
                return
            if k==K.Key_R and not e.isAutoRepeat():
                n=self.hit();self.set_selected(n);self.selected.emit(n);return
            if k in (K.Key_W,K.Key_A,K.Key_S,K.Key_D,K.Key_Up,K.Key_Down,K.Key_Left,K.Key_Right,K.Key_Space,K.Key_Q,K.Key_Control,K.Key_Shift) and not (e.modifiers() & Qt.KeyboardModifier.AltModifier):
                if not e.isAutoRepeat():self.keys.add(k)
                if not self.walk_timer.isActive():self.last_tick=time.monotonic();self.walk_timer.start()
                return
        if k==Qt.Key.Key_F:self.fit()
        elif k==Qt.Key.Key_Home:self.fit(reset=True)
        elif k in (Qt.Key.Key_Plus,Qt.Key.Key_Equal):self.zoom(.85)
        elif k==Qt.Key.Key_Minus:self.zoom(1.18)
        elif k in (Qt.Key.Key_Left,Qt.Key.Key_Right,Qt.Key.Key_Up,Qt.Key.Key_Down):
            end=self.transition[1] if self.transition else (self.target,self.distance,self.yaw,self.pitch)
            dy=.12 if k==Qt.Key.Key_Left else -.12 if k==Qt.Key.Key_Right else 0.; dp=.10 if k==Qt.Key.Key_Up else -.10 if k==Qt.Key.Key_Down else 0.
            self.move_to(end[0],end[1],end[2]+dy,end[3]+dp,duration=.2)
        else:super().keyPressEvent(e)

    def keyReleaseEvent(self,e):
        if e.key() in self.keys:
            if not e.isAutoRepeat():self.keys.discard(e.key())
            if not self.keys:self.walk_timer.stop()
            return
        super().keyReleaseEvent(e)
