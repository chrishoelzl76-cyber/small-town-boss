import bpy, bmesh
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath='/mnt/user-data/uploads/e7764a33-Breathing_Idle.fbx')
sc=bpy.context.scene
arm=[o for o in sc.objects if o.type=='ARMATURE'][0]
o=[o for o in sc.objects if o.type=='MESH'][0]
# Jacke vom Arm trennen (jacke.py)
exec(open('/mnt/project-files/figuren/jacke.py').read())
apply(arm,o)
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
act=arm.animation_data.action;act.name='Idle';arm.name='Armature'
sc.frame_start,sc.frame_end=[int(x) for x in act.frame_range];sc.render.fps=30
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.fbx(filepath='/tmp/bl/Sepp_Idle.fbx',use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,path_mode='COPY',embed_textures=True,bake_anim=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_simplify_factor=0.0,apply_scale_options='FBX_SCALE_ALL')
