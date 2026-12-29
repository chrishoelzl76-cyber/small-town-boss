import bpy, bmesh, sys
infile,dst,name=sys.argv[-3:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath='/mnt/user-data/uploads/e7764a33-Breathing_Idle.fbx')
sc=bpy.context.scene
arm=[o for o in sc.objects if o.type=='ARMATURE'][0]
o=[o for o in sc.objects if o.type=='MESH'][0]
# jede Fläche zusätzlich mit umgedrehter Seite, damit in Unreal keine Löcher entstehen
bm=bmesh.new();bm.from_mesh(o.data);bm.normal_update()
dup=bmesh.ops.duplicate(bm,geom=list(bm.faces)+list(bm.verts)+list(bm.edges))
bmesh.ops.reverse_faces(bm,faces=[g for g in dup['geom'] if isinstance(g,bmesh.types.BMFace)])
# die Innenseite 2 mm nach innen ruecken
k=1.0/o.matrix_world.to_scale().x
for g in dup['geom']:
    if isinstance(g,bmesh.types.BMVert):
        src=dup['vert_map'][g] if g in dup['vert_map'] else None
        g.co-=(src or g).normal*.002*k
bm.to_mesh(o.data);bm.free()
# Bewegung aus der zweiten Datei auf Sepps eigenes Skelett uebertragen
import mathutils
before=set(sc.objects)
bpy.ops.import_scene.fbx(filepath=infile)
new=[x for x in sc.objects if x not in before]
sarm=[x for x in new if x.type=='ARMATURE'][0]
sact=sarm.animation_data.action
f0,f1=[int(x) for x in sact.frame_range]
arm.animation_data_clear()
for b in arm.pose.bones: b.matrix_basis.identity()
hips=arm.pose.bones[0];ships=sarm.pose.bones[hips.name]
ratio=(arm.matrix_world@arm.data.bones[0].head_local).z/(sarm.matrix_world@sarm.data.bones[0].head_local).z
def shead(f):
    sc.frame_set(f);bpy.context.view_layer.update();return sarm.matrix_world@ships.head
a,b=shead(f0).copy(),shead(f1).copy();drift=mathutils.Vector((b.x-a.x,b.y-a.y,0))
if drift.length<.2: drift*=0
for pb in arm.pose.bones:
    c=pb.constraints.new('COPY_ROTATION');c.target=sarm;c.subtarget=pb.name
locs={}
for f in range(f0,f1+1):
    p=shead(f)-drift*((f-f0)/(f1-f0))
    locs[f]=p*ratio
tmp=bpy.data.objects.new('ziel',None);sc.collection.objects.link(tmp)
for f,p in locs.items(): tmp.location=p;tmp.keyframe_insert('location',frame=f)
c=hips.constraints.new('COPY_LOCATION');c.target=tmp
sc.frame_start,sc.frame_end=f0,f1;sc.render.fps=30
bpy.ops.object.select_all(action='DESELECT');arm.select_set(True);bpy.context.view_layer.objects.active=arm
bpy.ops.object.mode_set(mode='POSE');bpy.ops.pose.select_all(action='SELECT')
bpy.ops.nla.bake(frame_start=f0,frame_end=f1,only_selected=False,visual_keying=True,clear_constraints=True,bake_types={'POSE'})
bpy.ops.object.mode_set(mode='OBJECT')
for x in new+[tmp]: bpy.data.objects.remove(x)
arm.animation_data.action.name=name;arm.name='Armature'
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.fbx(filepath=dst,use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,path_mode='AUTO',embed_textures=False,bake_anim=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_simplify_factor=0.0,apply_scale_options='FBX_SCALE_ALL')

