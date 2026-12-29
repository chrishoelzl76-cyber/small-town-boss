import bpy, bmesh
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath='/tmp/bl/Sepp.fbx')
src=[o for o in bpy.context.scene.objects if o.type=='MESH'][0]
src.select_set(True);bpy.context.view_layer.objects.active=src
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
def topo(o,t):
    bm=bmesh.new();bm.from_mesh(o.data)
    nm=sum(1 for e in bm.edges if len(e.link_faces)!=2)
    seen=set();parts=[]
    for v in bm.verts:
        if v in seen: continue
        st=[v];seen.add(v);n=0
        while st:
            x=st.pop();n+=1
            for e in x.link_edges:
                y=e.other_vert(x)
                if y not in seen: seen.add(y);st.append(y)
        parts.append(n)
    print(t,'faces',len(bm.faces),'open/nonmanifold edges',nm,'parts',len(parts),sorted(parts)[::-1][:6]);bm.free()
topo(src,'src')
m=bpy.data.materials.new('s');m.use_nodes=True
def texnode(mat,img):
    t=mat.node_tree.nodes.new('ShaderNodeTexImage');t.image=img;mat.node_tree.nodes.active=t;return t
base=bpy.data.images.load('/tmp/bl/obj/Sepp.png')
t=texnode(m,base);em=m.node_tree.nodes.new('ShaderNodeEmission');out=m.node_tree.nodes['Material Output']
m.node_tree.links.new(t.outputs['Color'],em.inputs['Color']);m.node_tree.links.new(em.outputs[0],out.inputs['Surface'])
src.data.materials.clear();src.data.materials.append(m)
o=src.copy();o.data=src.data.copy();bpy.context.collection.objects.link(o)
src.select_set(False);o.select_set(True);bpy.context.view_layer.objects.active=o
bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=.003);bmesh.ops.holes_fill(bm,edges=bm.edges,sides=0);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(o.data);bm.free()
so=o.modifiers.new('so','SOLIDIFY');so.thickness=.016;so.offset=0;bpy.ops.object.modifier_apply(modifier='so')
o.data.remesh_voxel_size=0.007;bpy.ops.object.voxel_remesh()
# keep the largest piece only
bm=bmesh.new();bm.from_mesh(o.data);seen=set();comps=[]
for v in bm.verts:
    if v in seen: continue
    st=[v];seen.add(v);c=[v]
    while st:
        x=st.pop()
        for e in x.link_edges:
            y=e.other_vert(x)
            if y not in seen: seen.add(y);st.append(y);c.append(y)
    comps.append(c)
comps.sort(key=len,reverse=True);print('comps',[len(c) for c in comps[:5]])
bmesh.ops.delete(bm,geom=[v for c in comps[1:] for v in c],context='VERTS');bm.to_mesh(o.data);bm.free()
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.normals_make_consistent(inside=False);bpy.ops.object.mode_set(mode='OBJECT')
sm=o.modifiers.new('sm','SMOOTH');sm.iterations=4;sm.factor=.5;bpy.ops.object.modifier_apply(modifier='sm')
o.data.calc_loop_triangles()
md=o.modifiers.new('d','DECIMATE');md.ratio=30000/len(o.data.loop_triangles);bpy.ops.object.modifier_apply(modifier='d')
for p in o.data.polygons: p.use_smooth=True
topo(o,'clean')
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=1.15,island_margin=.003);bpy.ops.object.mode_set(mode='OBJECT')
new=bpy.data.images.new('Sepp2',2048,2048)
nm=bpy.data.materials.new('Sepp');nm.use_nodes=True;nt=texnode(nm,new)
o.data.materials.clear();o.data.materials.append(nm)
sc=bpy.context.scene;sc.render.engine='CYCLES';sc.cycles.samples=4
src.select_set(True);o.select_set(True);bpy.context.view_layer.objects.active=o
bpy.ops.object.bake(type='EMIT',use_selected_to_active=True,cage_extrusion=.035,max_ray_distance=0.0,margin=12)
new.filepath_raw='/tmp/bl/obj2/Sepp.png';new.file_format='PNG';new.save()
nm.node_tree.links.new(nt.outputs['Color'],nm.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
bpy.data.objects.remove(src);o.name=o.data.name='Sepp'
o.select_set(True);bpy.context.view_layer.objects.active=o
bpy.ops.wm.obj_export(filepath='/tmp/bl/obj2/Sepp.obj',export_selected_objects=True,path_mode='RELATIVE',forward_axis='NEGATIVE_Z',up_axis='Y')
sc.cycles.samples=24;sc.render.resolution_x=600;sc.render.resolution_y=800
import math
w=bpy.data.worlds.new('w');sc.world=w;w.use_nodes=True;w.node_tree.nodes['Background'].inputs[0].default_value=(.6,.6,.65,1)
sun=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN'));sun.data.energy=2.5;sun.rotation_euler=(math.radians(50),0,.5);sc.collection.objects.link(sun)
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c'));cam.data.type='ORTHO';cam.data.ortho_scale=2.0;sc.collection.objects.link(cam);sc.camera=cam
cam.location=(0,-5,.9);cam.rotation_euler=(math.radians(90),0,0);sc.render.filepath='/tmp/bl/clean.png';bpy.ops.render.render(write_still=True)
