# Jacke vom Arm trennen: nur was wirklich Arm ist, folgt den Armknochen
import bpy,bmesh,mathutils
import numpy as np
from mathutils import Vector
def seg(p,a,b):
    ab=b-a;t=max(0,min(1,(p-a).dot(ab)/ab.length_squared));return (p-(a+ab*t)).length
def fix(a,o,verbose=False,R_up=.085,R_fore=.085,R_hand=.14,ztop=1.05):
    M=a.matrix_world;W=o.matrix_world
    names={g.index:g.name for g in o.vertex_groups}
    armidx={s:{i for i,n in names.items() if n.startswith('mixamorig:'+s) and any(k in n for k in ('Arm','Hand'))} for s in ('Left','Right')}
    head=lambda n:M@a.data.bones['mixamorig:'+n].head_local
    img=[n for n in o.data.materials[0].node_tree.nodes if n.type=='TEX_IMAGE'][0].image
    w,h=img.size;px=np.array(img.pixels[:],dtype=np.float32).reshape(h,w,4)
    uv=o.data.uv_layers.active.data;cols=[[] for _ in o.data.vertices]
    for l in o.data.loops:
        u,v=uv[l.index].uv;cols[l.vertex_index].append(px[int((v%1)*(h-1)),int((u%1)*(w-1)),:3])
    luma=[float(np.mean(c,axis=0)@np.array((.3,.59,.11))) if c else 0 for c in cols]
    nb=[[] for _ in o.data.vertices]
    for e in o.data.edges:
        i,j=e.vertices;nb[i].append(j);nb[j].append(i)
    for _ in range(4):
        luma=[(luma[i]+sum(luma[j] for j in nb[i]))/(1+len(nb[i])) for i in range(len(luma))]
    kind={}  # vertex -> 'Left'/'Right'/'body'
    for v in o.data.vertices:
        p=W@v.co
        for s in ('Left','Right'):
            wa=sum(g.weight for g in v.groups if g.group in armidx[s])
            if wa<.02: continue
            if p.z>ztop: continue
            sh,el,wr=head(s+'Arm'),head(s+'ForeArm'),head(s+'Hand');tip=M@a.data.bones['mixamorig:%sHand'%s].tail_local
            tip=wr+(tip-wr).normalized()*.17
            du,df,dh=seg(p,sh,el)/R_up,seg(p,el,wr)/R_fore,seg(p,wr,tip)/R_hand
            inside=min(du,df,dh)<1 or (p-el).length<.115 and (p.x-el.x)*(1 if s=='Left' else -1)>-.07
            # dunkles Leder auf der Körperseite gehört zur Jacke
            sign=1 if s=='Left' else -1
            zz=max(min(p.z,sh.z),wr.z)
            axis_x=el.x+(wr.x-el.x)*(el.z-zz)/(el.z-wr.z) if zz<el.z else sh.x+(el.x-sh.x)*(sh.z-zz)/(sh.z-el.z)
            medial=(axis_x-p.x)*sign
            if luma[v.index]<.22 and medial>.06 and p.z>wr.z+.02 and min(df,dh)*.085>.062: inside=False
            if (p-el).length<.15 and luma[v.index]>.2 and p.z>el.z-.09: inside=True
            kind[v.index]=s if inside else 'body'
    for _ in range(3):
        new=dict(kind)
        for i,k in kind.items():
            near=[kind[j] for j in nb[i] if j in kind]
            if near:
                best=max(set(near),key=near.count)
                if near.count(best)>len(near)*.6: new[i]=best
        kind=new
    return kind,armidx

def apply(a,o):
    kind,armidx=fix(a,o)
    M=a.matrix_world;W=o.matrix_world
    head=lambda n:M@a.data.bones['mixamorig:'+n].head_local
    vg={g.name.split(':')[-1]:g.index for g in o.vertex_groups}
    for n in ('Spine','Spine1','Spine2','RightArm','RightForeArm','RightHand','LeftArm','LeftForeArm','LeftHand'):
        if n not in vg: vg[n]=o.vertex_groups.new(name='mixamorig:'+n).index
    allarm=armidx['Left']|armidx['Right']
    bm=bmesh.new();bm.from_mesh(o.data);bm.verts.ensure_lookup_table();bm.faces.ensure_lookup_table()
    lay=bm.verts.layers.deform.verify()
    orig=bm.verts.layers.int.new('orig')
    for v in bm.verts: v[orig]=v.index
    face={}
    for f in bm.faces:
        k=[kind.get(v.index) for v in f.verts]
        arms=[x for x in k if x in ('Left','Right')];body=k.count('body')
        if arms and len(arms)>=body: face[f]=arms[0]
        elif body: face[f]='body'
    cut=[e for e in bm.edges if len({('arm' if face.get(f) in ('Left','Right') else face.get(f)) for f in e.link_faces}&{'arm','body'})==2]
    bmesh.ops.split_edges(bm,edges=cut)
    # abgetrennte Krümel entfernen
    seen=set();junk=[]
    for v in bm.verts:
        if v in seen: continue
        st=[v];seen.add(v);part=[]
        while st:
            x=st.pop();part.append(x)
            for e in x.link_edges:
                y=e.other_vert(x)
                if y not in seen: seen.add(y);st.append(y)
        if len(part)<150 and all(.65<(W@x.co).z<1.08 and abs((W@x.co).x)>.15 for x in part): junk+=part
    print('JACKE: Krümel',len(junk))
    bmesh.ops.delete(bm,geom=junk,context='VERTS')
    bm.verts.ensure_lookup_table()
    face={f:k for f,k in face.items() if f.is_valid}
    zs=[head(n).z for n in ('Spine','Spine1','Spine2')]
    def spine(z):
        if z<=zs[0]: return {vg['Spine']:1.0}
        for i,(x,y) in enumerate((('Spine','Spine1'),('Spine1','Spine2'))):
            if z<=zs[i+1]:
                t=(z-zs[i])/(zs[i+1]-zs[i]);return {vg[x]:1-t,vg[y]:t}
        return {vg['Spine2']:1.0}
    n_body=n_arm=0
    for v in bm.verts:
        sides={face.get(f) for f in v.link_faces}
        d=v[lay];p=W@v.co
        if sides&{'Left','Right'} and 'body' not in sides:
            s=(sides&{'Left','Right'}).pop()
            keep={i:w for i,w in d.items() if i in armidx[s]}
            # nur Armknochen: nichts mehr vom Körper
            if p.z<head(s+'Arm').z-.09:
                if sum(keep.values())<.05:
                    el,wr=head(s+'ForeArm'),head(s+'Hand')
                    keep={vg[s+('Arm' if p.z>el.z else 'ForeArm' if p.z>wr.z else 'Hand')]:1.0}
                t=sum(keep.values());d.clear()
                for i,w in keep.items(): d[i]=w/t
                n_arm+=1
        elif 'body' in sides and not sides&{'Left','Right'}:
            wa=sum(w for i,w in d.items() if i in allarm)
            if wa>0:
                new={i:w for i,w in d.items() if i not in allarm}
                for i,w in spine(p.z).items(): new[i]=new.get(i,0)+w*wa
                d.clear()
                for i,w in new.items(): d[i]=w
                n_body+=1
    # Übergang zur Achsel: die Seite der Jacke folgt dem Arm nach oben hin nur langsam
    for v in bm.verts:
        p=W@v.co
        if not 1.04<p.z<1.16: continue
        d=v[lay]
        for s,sign in (('Left',1),('Right',-1)):
            sh=head(s+'Arm')
            inner=(sh.x-p.x)*sign
            wa=sum(w for i,w in d.items() if i in armidx[s])
            if wa<=0 or inner<=0: continue
            f=max(0,1-inner/.09)*.5+.5*max(0,min(1,(p.z-1.04)/.12))
            f=max(0,min(1,f))
            lost=wa*(1-f)
            for i in [i for i in d.keys() if i in armidx[s]]: d[i]=d[i]*f
            d[vg['Spine2']]=d.get(vg['Spine2'],0)+lost
    bm.verts.layers.int.remove(orig)
    bm.to_mesh(o.data);bm.free()
    print('JACKE: Körper',n_body,'Arm',n_arm,'Schnittkanten',len(cut))
