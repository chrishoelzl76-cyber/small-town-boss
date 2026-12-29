import bpy, math, mathutils
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath='/mnt/user-data/uploads/95619bd9-sample_2026-12-28T235046.128.glb')
ms=[o for o in bpy.context.scene.objects if o.type=='MESH']
for o in ms: o.select_set(True)
bpy.context.view_layer.objects.active=ms[0]
bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
if len(ms)>1: bpy.ops.object.join()
o=bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
def stats(t):
    o.data.calc_loop_triangles()
    co=[v.co for v in o.data.vertices]
    mn=[min(c[i] for c in co) for i in range(3)];mx=[max(c[i] for c in co) for i in range(3)]
    print(t,'tris',len(o.data.loop_triangles),'verts',len(co),'min',[round(a,3) for a in mn],'max',[round(a,3) for a in mx],'mats',len(o.data.materials))
    return mn,mx
mn,mx=stats('in')
for i in bpy.data.images: print('img',i.name,i.size[:])
# weld seams, reduce
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.remove_doubles(threshold=1e-5);bpy.ops.object.mode_set(mode='OBJECT')
stats('weld')
n=len(o.data.loop_triangles)
if n>40000:
    m=o.modifiers.new('d','DECIMATE');m.ratio=40000/n;bpy.ops.object.modifier_apply(modifier='d')
mn,mx=stats('dec')
s=1.75/(mx[2]-mn[2]);c=((mn[0]+mx[0])/2,(mn[1]+mx[1])/2,mn[2])
for v in o.data.vertices: v.co=(v.co-mathutils.Vector(c))*s
stats('out')
# render check: front and side
sc=bpy.context.scene
sc.render.engine='CYCLES';sc.cycles.samples=24;sc.render.resolution_x=600;sc.render.resolution_y=800
w=bpy.data.worlds.new('w');sc.world=w;w.use_nodes=True;w.node_tree.nodes['Background'].inputs[0].default_value=(.6,.6,.65,1);w.node_tree.nodes['Background'].inputs[1].default_value=1
sun=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN'));sun.data.energy=2.5;sun.rotation_euler=(math.radians(50),0,math.radians(30));sc.collection.objects.link(sun)
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c'));cam.data.type='ORTHO';cam.data.ortho_scale=2.0;sc.collection.objects.link(cam);sc.camera=cam
for n_,a in (('front',0),('side',90),('back',180)):
    r=math.radians(a);cam.location=(5*math.sin(r),-5*math.cos(r),.9);cam.rotation_euler=(math.radians(90),0,r)
    sc.render.filepath=f'/tmp/bl/{n_}.png';bpy.ops.render.render(write_still=True)
bpy.data.objects.remove(cam);bpy.data.objects.remove(sun)
o.name=o.data.name='Sepp'
for i,img in enumerate(bpy.data.images):
    if img.size[0]:
        img.filepath_raw=f'/tmp/bl/sepp_tex{i}.png';img.file_format='PNG';img.save()
o.select_set(True)
bpy.ops.export_scene.fbx(filepath='/tmp/bl/Sepp.fbx',use_selection=True,path_mode='COPY',embed_textures=True,object_types={'MESH'},axis_forward='-Z',axis_up='Y',apply_scale_options='FBX_SCALE_ALL')
