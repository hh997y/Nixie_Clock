"""Run with python draw.py. Dependencies: ezdxf, reportlab. All geometry in mm."""
from pathlib import Path
from math import sqrt,dist
from reportlab.pdfgen.canvas import Canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor
import ezdxf,zipfile
root=Path(__file__).resolve().parent/'RevA1'
cut=root/'CUT'
cut.mkdir(exist_ok=True,parents=True)
W,H,R=204.5,60.1,7
bolt=5.5
# Main PCB datum at lower left via centre (16.819, 63.681). Front = DIP side.
mx=[7,197.5]; my=[7,53.095]
mount=[(x,y,bolt) for x in mx for y in my]
tx=[30,55,90,115,150,175]
sx=[72.5,132.5]
# The 13-pin rings and the separator pads have different Y centres.
# Ring centres from the drill pattern, relative to the front left mount.
# X is rounded to 0.01 mm, Y to 0.001 mm.
holes=sorted([(x,26.012,20.5) for x in tx]+[(x,26.095,8.5) for x in sx])
q=sqrt(2)-1
outline=[(R,0,0),(W-R,0,q),(W,R,0),(W,H-R,q),(W-R,H,0),(R,H,q),(0,H-R,0),(0,R,q)]
def export(name,items):
 doc=ezdxf.new('R2000',units=4);m=doc.modelspace()
 doc.header['$MEASUREMENT']=1
 for x,y,d in items:m.add_circle((x,y),d/2)
 m.add_lwpolyline(outline,format='xyb',close=True)
 file=cut/(name+'.dxf');doc.saveas(file)
 svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" viewBox="0 0 {W} {H}" stroke="black" stroke-width="0.01" fill="none">\n'
 for x,y,d in items:svg+=f'<circle cx="{x}" cy="{H-y:.3f}" r="{d/2}"/>\n'
 (cut/(name+'.svg')).write_text(svg+f'<rect width="{W}" height="{H}" rx="{R}"/></svg>\n')
 doc=ezdxf.readfile(file);ms=doc.modelspace()
 assert doc.units==4 and not doc.audit().errors and len(ms)==1+len(items)
 assert ms.query('LWPOLYLINE')[0].closed
 for e,(x,y,d) in zip(ms.query('CIRCLE'),items):
  assert dist(e.dxf.center,(x,y,0))<1e-5 and e.dxf.radius==d/2
 gap=min(dist(a[:2],b[:2])-(a[2]+b[2])/2 for a in items for b in items if a!=b)
 assert gap>=3
 print(name,len(items),gap)
export('01-TOP',mount+holes)
export('02-BASE',mount)
for name,weight in [('cn','Light'),('bold','Medium')]:
 pdfmetrics.registerFont(TTFont(name,'/System/Library/Fonts/STHeiti '+weight+'.ttc',subfontIndex=1))
ink='#132E37';teal='#007E79';light='#D8F1EF';amber='#B75922';grey='#496773';white='#FFFFFF'
c=Canvas(str(root/'IN14-A1.pdf'),pagesize=(297*mm,210*mm))
c.setTitle('IN-14   /   两片式亚克力面板')
def pen(s=ink,l=.24):c.setStrokeColor(HexColor(s));c.setLineWidth(l)
def fill(s): c.setFillColor(HexColor(s))
def text(x,y,t,size=3.4,col=ink,align=0,font='cn'):
 fill(col);c.setFont(font,size);[c.drawString,c.drawCentredString,c.drawRightString][align](x,y,t)
def line(x,y,X,Y,s=ink,w=.2):pen(s,w);c.line(x,y,X,Y)
def box(x,y,w,h,s,r=0):fill(s);c.roundRect(x,y,w,h,r,stroke=0,fill=1)
def title(n,t,sub):
 c.scale(mm,mm)
 text(15,197,'IN–14    /    NIXIE CLOCK                                         ACRYLIC     •     02 PCS',3.2,teal,0,'Helvetica-Bold')
 text(282,197,f'REV   A1    /     {n:02}    —    03',3.2,grey,2,'Helvetica')
 line(15,193,282,193,ink,.35)
 text(15,181,t,7,ink,0,'bold');text(282,182,sub,3.4,grey,2)
def plate(x,y,items,color=white,mark=False,stroke=ink,weight=.24):
 pen(stroke,weight);fill(color);c.roundRect(x,y,W,H,R,fill=1)
 for a,b,d in items:
  pen(stroke,weight);fill(white);c.circle(x+a,y+b,d/2,fill=1)
  if mark:
   line(x+a-1.7,y+b,x+a+1.7,y+b,teal,.13);line(x+a,y+b-1.7,x+a,y+b+1.7,teal,.13)
def end():c.showPage()
title(1,'双层透明亚克力  /  装配示意','原板四孔定位     ·     透明浇铸 PMMA     ·     各 1 件')
def plane(y,kind):
 c.saveState();c.transform(.91,0,.37,.42,34,y)
 for dy in (-3,0):
  plate(0,dy,mount+(holes if kind==1 else []),[light,'#E4F7F7','#334850'][kind] if dy==0 else '#88BABA',False,teal if kind!=2 else ink,.45)
 if kind==2:
  for a,b,d in holes:
   pen('#FFC17F',.55);fill('#674437');c.circle(a,b,d/2-.8,fill=1)
  for a in tx:
   box(a-9,6,18,8,ink,1)
   for j in range(8):box(a-8+j*2.2,5.4,1,.8,'#EBCD95')
  box(160,42,13,14,ink,1);box(175,44,10,10,ink)
  for k in range(3):box(2,23+k*10,6,5,'#C2CBC7')
 c.restoreState()
plane(57,0)
for y in (57,97):
 for a,b,d in mount:
  x=34+.91*a+.37*b;v=y+.42*b
  line(x,v,x,v+40,'#D6A265',2.6);line(x-.7,v,x-.7,v+40,'#F4CE92',.6)
 if y==57:plane(97,2)
plane(137,1)
for y,t,sub in [(151,'上盖   /   3 mm','6 个管孔 + 2 个分隔管孔'),(111,'原 PCB','四角上下各一根螺柱'),(71,'底板   /   3 mm','只开 4 个通孔')]:
 line(239,y,246,y,teal,.4);text(248,y,t,3.7,ink,0,'bold');text(248,y-6,sub,2.75,grey)
text(15,166,'拆分示意，灯管省略',3,grey)
line(15,49,282,49)
for x,h,lines in [(15,'01   /   固定方式',['核对螺纹和有效牙长，另配四根上柱。','上柱公牙穿过 PCB，旋入下柱母牙。','两片外侧用盘头螺钉配平垫，轻拧固定。']),(108,'02   /   高度试配',['上柱先试 15 mm，实测需高于最高元件。','下柱需避开升压板、焊脚，底板下加脚垫。','两面均建议留至少 2 mm 机械余量。']),(200,'03   /   先核实实物',['先试套大管，按小孔位置调整分隔套管。','检查电源插头、侧键及 ISP 插头净空。','开放侧面，不能作为防触电外壳。'])]:
 text(x,40,h,4,teal,0,'bold')
 for j,t in enumerate(lines):text(x,32-j*6,t,3.25,grey)
text(15,9,'断电并确认高压已放电后再量尺寸或装配。不要让螺柱、垫片或板边碰到裸露焊点。',3.45,amber)
end()
title(2,'加工尺寸  /  上盖与底板','单位 mm     ·     从上方看     ·     原点为外框左下角理论交点')
x,y=42,101
plate(x,y,mount+holes,light,True)
def hd(a,b,v,t):
 line(a,v,b,v,grey)
 for u in [a,b]:line(u,v-1.6,u,v+1.6,grey)
 box((a+b)/2-11,v-2,22,4,white);text((a+b)/2,v-1.25,t,3.6,ink,1,'Helvetica')
def vd(a,b,u,t):
 line(u,a,u,b,grey)
 for v in [a,b]:line(u-1.6,v,u+1.6,v,grey)
 c.saveState();c.translate(u,(a+b)/2);c.rotate(90);box(-10,-2,20,4,white);text(0,-1.2,t,3.6,ink,1,'Helvetica');c.restoreState()
hd(x,x+W,170,'204.50');hd(x+7,x+197.5,94,'190.50')
vd(y,y+H,29,'60.10');vd(y+7,y+53.095,258,'46.095')
for a,b,d in holes:text(x+a,110,f'{a:g}',3.3,teal,1,'Helvetica')
text(144,143,'大孔 Y = 26.012     /     小孔 Y = 26.095',3.3,teal,1)
text(144,86,'前侧   /   驱动芯片朝向观察者，左侧为按键端',3.5,grey,1)
text(15,74,'孔位表    /    两片同向，不镜像',4,ink,0,'bold')
for k,t in enumerate([['适用','成品孔径','X 坐标','Y 坐标'],['两片 · 各 4 孔',f'Ø{bolt}','7.00、197.50','7.00、53.095（组合）'],['上盖 · 6 孔','Ø20.5','30、55、90、115、150、175','26.012'],['上盖 · 2 孔','Ø8.5','72.5、132.5','26.095']]):
 v=61-10*k;box(15,v,267,10,ink if k==0 else '#EDF6F5' if k%2 else '#F6F8F8')
 for u,txt in zip([19,76,118,222],t):text(u,v+3.3,txt,3.6,white if k==0 else ink)
text(15,20,'外框四角 R7。按成品尺寸切割，切缝由加工方补偿。建议孔心公差 ±0.15 mm，先切内孔再切外框，去毛刺。',3.5)
text(15,11,f'固定孔 Ø{bolt} 通孔。上盖、底板各 1 件。透明浇铸亚克力厚 3 mm，单面平切，无沉孔。',3.4,amber)
end()
title(3,'原尺寸试套纸样','A4 横向     /     100% 实际大小     /     关闭适应页面')
x=(297-W)/2
for v,t,it in [(109,'01   上盖    •    上边靠电源插头，左边靠按键',mount+holes),(34,'02   底板    •    与上盖同向',mount)]:
 text(x,v+63,t,3,teal)
 plate(x,v,it,weight=.13)
hd(x,x+100,22,'100 mm')
text(156,21,'先量左侧校准线。若长度不对，请检查打印缩放。',3.3,amber)
text(x,11,'剪下外框并挖孔，断电后平行试套。确认玻璃管不碰孔壁、四孔对齐，再交加工。',3.3,grey)
end();c.save()
with zipfile.ZipFile(root/'IN14-A1.zip','w',zipfile.ZIP_DEFLATED) as z:
 for f in [cut/'01-TOP.dxf',cut/'02-BASE.dxf',root/'IN14-A1.pdf']:z.write(f,f.name)
