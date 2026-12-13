extends Node3D

const MINT := Color("#89ffe0")
const BLUE := Color("#45adff")
const AMBER := Color("#ffd082")
const PINK := Color("#ff678b")
const VIOLET := Color("#9a85ff")
const METAL := Color("#22618c")
const PLAYER_Z := 8.7
const WIDTH := 8.8
# Bottom two rows: 20 bees. Middle two: 16 butterflies. Top: 4 bosses.
const ROW_SIZE := [4, 8, 8, 10, 10]
const STANDBY_POINTS := [150, 80, 50]
const FLIGHT_POINTS := [400, 160, 100]
var ship: Node3D
var actors: Node3D
var camera: Camera3D
var score_label: Label
var state_label: Label
var center_panel: PanelContainer
var center_title: Label
var center_note: Label
var shots: Array[Dictionary] = []
var bolts: Array[Dictionary] = []
var foes: Array[Dictionary] = []
var sparks: Array[Dictionary] = []
var t := 0.0
var angle := 0.0
var wave_time := 0.0
var x := 0.0
var score := 0
var lives := 3
var wave := 1
var best := 0
var previous_input := 0
var safe := 0.0
var playing := false
var clear_time := 0.0
var flat_view := true
var touch_mask := 0
var materials: Dictionary = {}
var audio: Dictionary = {}
var sound_nodes: Array[AudioStreamPlayer] = []
var sound_index := 0

func _ready() -> void:
	make_arena()
	make_interface()
	if "--smoke" in OS.get_cmdline_user_args():
		call_deferred("smoke")
	elif "--stage1-trace" in OS.get_cmdline_user_args():
		call_deferred("trace_stage1")
	else:
		bake_audio()
		show_intermission("GALAGA\n3D STUDY", "Stage 1 reconstruction  /  Press ENTER")

func material(color: Color, glow: float = 0.0) -> StandardMaterial3D:
	var key := str(color) + str(glow)
	if materials.has(key):
		return materials[key]
	var out := StandardMaterial3D.new()
	out.albedo_color = color
	out.metallic = 0.28 if glow == 0.0 else 0.0
	out.roughness = 0.43
	if glow > 0.0:
		out.emission_enabled = true
		out.emission = color
		out.emission_energy_multiplier = glow
	materials[key] = out
	return out

func part(parent: Node3D, mesh: Mesh, p: Vector3, color: Color, glow: float = 0.0) -> MeshInstance3D:
	var n := MeshInstance3D.new()
	n.mesh = mesh
	n.material_override = material(color, glow)
	n.position = p
	parent.add_child(n)
	return n

func box(parent: Node3D, p: Vector3, dims: Vector3, color: Color, glow: float = 0.0) -> MeshInstance3D:
	var m := BoxMesh.new()
	m.size = dims
	return part(parent, m, p, color, glow)

func crystal(parent: Node3D, p: Vector3, radius: float, height: float, color: Color, glow: float = 0.0) -> MeshInstance3D:
	var m := CylinderMesh.new()
	m.top_radius = 0.025
	m.bottom_radius = radius
	m.height = height
	m.radial_segments = 4
	return part(parent, m, p, color, glow)

func hull(parent: Node3D, hostile: bool, color: Color) -> Node3D:
	var n := Node3D.new()
	parent.add_child(n)
	var body := crystal(n, Vector3(0, 0, -0.13), 0.37, 1.20, color, 0.14)
	body.rotation.x = -PI / 2
	body.scale.x = 0.85
	box(n, Vector3(0, 0, 0.25), Vector3(0.31, 0.21, 0.57), Color("#15253a"))
	box(n, Vector3(0, 0.17, -0.05), Vector3(0.20, 0.13, 0.45), MINT if not hostile else color, 0.75)
	for sign_x in [-1.0, 1.0]:
		var wing := crystal(n, Vector3(sign_x * 0.40, -0.04, 0.02), 0.32, 0.93, color, 0.07)
		wing.rotation = Vector3(-PI / 2, sign_x * 0.47, 0)
		wing.scale = Vector3(0.86, 1.0, 0.48)
		box(n, Vector3(sign_x * 0.42, 0.04, 0.35), Vector3(0.16, 0.15, 0.44), Color("#213852"))
		box(n, Vector3(sign_x * 0.42, 0.06, 0.57), Vector3(0.12, 0.1, 0.16), BLUE if not hostile else color, 1.1)
	if hostile:
		n.rotate_y(PI)
	return n

func make_arena() -> void:
	var environment := WorldEnvironment.new()
	environment.environment = Environment.new()
	environment.environment.background_mode = Environment.BG_COLOR
	environment.environment.background_color = Color("#01030b")
	environment.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.environment.ambient_light_color = Color("#c5dcff")
	environment.environment.ambient_light_energy = 0.48
	add_child(environment)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-58,-36,0)
	key.light_energy = 1.34
	key.light_color = Color("#c4dfff")
	add_child(key)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-36,145,0)
	fill.light_energy = 0.65
	fill.light_color = Color("#8299ff")
	add_child(fill)
	for side in [-1.0, 1.0]:
		box(self, Vector3(side * 9.55,-0.18,0), Vector3(0.035,0.045,23), BLUE, 0.4)
		for i in 12:
			box(self, Vector3(side * 9.6,-0.10,float(i)*2.0-11.0), Vector3(0.32,0.06,0.07), MINT, 0.3)
	var sky := MultiMesh.new()
	sky.transform_format = MultiMesh.TRANSFORM_3D
	var star := BoxMesh.new()
	star.size = Vector3(0.043,0.043,0.043)
	star.material = material(Color("#729ecc"), 0.33)
	sky.mesh = star
	sky.instance_count = 205
	var rng := RandomNumberGenerator.new()
	rng.seed = 1617
	for i in sky.instance_count:
		var k := rng.randf_range(0.6,1.65)
		sky.set_instance_transform(i, Transform3D(Basis.from_scale(Vector3.ONE*k), Vector3(rng.randf_range(-19,19),rng.randf_range(-7,-2),rng.randf_range(-18,18))))
	var stars := MultiMeshInstance3D.new()
	stars.multimesh = sky
	add_child(stars)
	actors = Node3D.new()
	actors.name = "FlightDeck"
	add_child(actors)
	ship = hull(self,false,BLUE)
	ship.position = Vector3(0,0,PLAYER_Z)
	ship.scale = Vector3.ONE * 1.33
	camera = Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 27.8
	add_child(camera)
	place_camera()

func place_camera() -> void:
	camera.position = Vector3(0,34,0.05 if flat_view else 11.7)
	camera.look_at(Vector3.ZERO,Vector3.FORWARD)

func add_label(parent: Control, caption: String, font_size: int, tint: Color, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var label := Label.new()
	label.text = caption
	label.add_theme_font_size_override("font_size",font_size)
	label.add_theme_color_override("font_color",tint)
	label.horizontal_alignment = align
	parent.add_child(label)
	return label

func panel_style(fill: Color, edge: Color) -> StyleBoxFlat:
	var st := StyleBoxFlat.new()
	st.bg_color = fill
	st.border_color = edge
	st.set_border_width_all(1)
	st.set_corner_radius_all(9)
	st.content_margin_left = 20
	st.content_margin_right = 20
	st.content_margin_top = 14
	st.content_margin_bottom = 14
	return st

func make_interface() -> void:
	var ui := CanvasLayer.new()
	add_child(ui)
	var screen := Control.new()
	ui.add_child(screen)
	screen.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	screen.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var top := PanelContainer.new()
	screen.add_child(top)
	top.add_theme_stylebox_override("panel", panel_style(Color("#101b30"),Color("#375876")))
	top.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	top.offset_left = 8
	top.offset_top = 6
	top.offset_right = -8
	var top_row := HBoxContainer.new()
	top.add_child(top_row)
	score_label = add_label(top_row,"",18,MINT)
	score_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	state_label = add_label(top_row,"",18,AMBER,HORIZONTAL_ALIGNMENT_RIGHT)
	var lower := PanelContainer.new()
	screen.add_child(lower)
	lower.add_theme_stylebox_override("panel", panel_style(Color("#101b30"),Color("#375876")))
	lower.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	lower.offset_left = 15
	lower.offset_right = -15
	lower.offset_top = -65
	lower.offset_bottom = -14
	add_label(lower,"←  →  MOVE     /     SPACE  FIRE     /     TAB  CAMERA",14,Color("#adbfdb"),HORIZONTAL_ALIGNMENT_CENTER)
	center_panel = PanelContainer.new()
	screen.add_child(center_panel)
	center_panel.add_theme_stylebox_override("panel",panel_style(Color(0.04,0.07,0.14,0.94),Color("#5bc5cf")))
	center_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	center_panel.offset_left = -200
	center_panel.offset_right = 200
	center_panel.offset_top = -129
	center_panel.offset_bottom = 129
	var stack := VBoxContainer.new()
	stack.add_theme_constant_override("separation",12)
	center_panel.add_child(stack)
	add_label(stack,"FLIGHT DECK   /   GODOT 3D   /   01",14,MINT,HORIZONTAL_ALIGNMENT_CENTER)
	center_title = add_label(stack,"",40,Color("#f1f9ff"),HORIZONTAL_ALIGNMENT_CENTER)
	center_note = add_label(stack,"",16,Color("#adbfdb"),HORIZONTAL_ALIGNMENT_CENTER)
	var start := Button.new()
	start.text = "LAUNCH"
	start.focus_mode = Control.FOCUS_NONE
	start.add_theme_font_size_override("font_size",19)
	start.add_theme_stylebox_override("normal",panel_style(Color("#153e4e"),Color("#68d2cf")))
	start.pressed.connect(start_run)
	stack.add_child(start)
	refresh_hud()

func show_intermission(title: String, note: String) -> void:
	center_title.text = title
	center_note.text = note
	center_panel.show()

func refresh_hud() -> void:
	score_label.text = "1UP %06d       HIGH %06d" % [score,best]
	state_label.text = "STAGE %02d  /  %d" % [wave,lives]

func bake_audio() -> void:
	for name in ["shot","hit","lose","wave"]:
		var data := PackedByteArray()
		var length: float = {"shot":0.09,"hit":0.14,"lose":0.28,"wave":0.23}[name]
		data.resize(int(22050.0*length)*2)
		var phase := 0.0
		for i in range(data.size()/2):
			var u := float(i)/(data.size()/2.0)
			var hz: float = {"shot":950-650*u,"hit":240-100*u,"lose":160-120*u,"wave":390+290*u}[name]
			phase += TAU*hz/22050.0
			var value := (sin(phase)*0.72+sin(phase*2.01)*0.19)*pow(1.0-u,2.2)
			data.encode_s16(i*2,int(value*8000))
		var clip := AudioStreamWAV.new()
		clip.format = AudioStreamWAV.FORMAT_16_BITS
		clip.mix_rate = 22050
		clip.data = data
		audio[name] = clip
	for i in 8:
		var s := AudioStreamPlayer.new()
		s.volume_db = -15
		add_child(s)
		sound_nodes.append(s)

func sound(name: String) -> void:
	if sound_nodes.is_empty(): return
	var p := sound_nodes[sound_index%8]
	sound_index += 1
	p.stream = audio[name]
	p.play()

func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if event.physical_keycode == KEY_ENTER and not playing: start_run()
		if event.physical_keycode == KEY_TAB:
			flat_view = not flat_view
			place_camera()
		if event.physical_keycode == KEY_ESCAPE and playing:
			playing = false
			show_intermission("SORTIE ENDED","Press ENTER to start a fresh run")

func start_run() -> void:
	for n in actors.get_children(): n.queue_free()
	foes.clear()
	shots.clear()
	bolts.clear()
	sparks.clear()
	t = 0
	x = 0
	wave = 1
	score = 0
	lives = 3
	previous_input = 0
	safe = 0
	ship.visible = true
	ship.position.x = 0
	playing = true
	center_panel.hide()
	spawn_wave()
	refresh_hud()

func spawn_wave() -> void:
	wave_time = 0
	clear_time = 0
	var index := 0
	for row in ROW_SIZE.size():
		for col in ROW_SIZE[row]:
			var kind := 0 if row == 0 else 1 if row < 3 else 2
			var tint := Color("#53d176") if kind==0 else Color("#ea5263") if kind==1 else Color("#487bff")
			var n := hull(actors,true,tint)
			n.scale = Vector3.ONE * (1.05 if kind==0 else 0.88)
			n.position = Vector3(0,0,-19)
			n.hide()
			var group := 0 if row==0 or (row in [1,2] and col in [3,4]) else 1 if row<3 and col<3 else 2 if row<3 else 3 if row==3 else 4
			foes.append({"node":n,"id":index,"row":row,"col":col,"kind":kind,"hp":2 if kind==0 else 1,"dive":false,"color":tint,"group":group})
			index += 1
	var group_sizes := [0,0,0,0,0]
	for e in foes:
		e.entry = float(e.group)*1.92+float(group_sizes[e.group])*0.125
		group_sizes[e.group] += 1
	sound("wave")

func key_mask() -> int:
	var mask := 0
	var pads := Input.get_connected_joypads()
	var h := 0.0 if pads.is_empty() else Input.get_joy_axis(pads[0],JOY_AXIS_LEFT_X)
	if Input.is_physical_key_pressed(KEY_LEFT) or Input.is_physical_key_pressed(KEY_A) or h < -0.42 or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_DPAD_LEFT)): mask |= 1
	if Input.is_physical_key_pressed(KEY_RIGHT) or Input.is_physical_key_pressed(KEY_D) or h > 0.42 or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_DPAD_RIGHT)): mask |= 2
	if Input.is_physical_key_pressed(KEY_SPACE) or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_A)): mask |= 4
	return mask

func _physics_process(dt: float) -> void:
	if playing and "--smoke" not in OS.get_cmdline_user_args():
		simulate(dt,key_mask())

func simulate(dt: float, mask: int) -> void:
	t += dt
	wave_time += dt
	var move := (1 if mask&2 else 0)-(1 if mask&1 else 0)
	x = clampf(x+float(move)*11.8*dt,-WIDTH,WIDTH)
	angle = lerpf(angle,-float(move)*0.29,minf(1.0,dt*14.0))
	ship.position.x = x
	ship.rotation.z = angle
	safe = maxf(0,safe-dt)
	ship.visible = safe == 0 or int(safe*14)%2==0
	if (mask&4) and not (previous_input&4) and shots.size()<2:
		var shot := box(actors,Vector3(x,0.2,PLAYER_Z-0.75),Vector3(0.10,0.1,0.65),MINT,1.3)
		shots.append({"node":shot})
		sound("shot")
	previous_input = mask
	for e in foes:
		update_foe(e)
	for p in range(shots.size()-1,-1,-1):
		var shot: Node3D = shots[p].node
		shot.position.z -= 27.0*dt
		if shot.position.z < -13:
			shot.queue_free()
			shots.remove_at(p)
			continue
		for j in range(foes.size()-1,-1,-1):
			var e: Dictionary = foes[j]
			var n: Node3D = e.node
			if n.visible and absf(n.position.x-shot.position.x)<0.58 and absf(n.position.z-shot.position.z)<0.48:
				e.hp -= 1
				burst(n.position,e.color,6 if e.hp==0 else 3)
				if e.hp == 0:
					score += hit_value(e.kind, e.dive or not e.get("settled",false))
					best = maxi(best,score)
					n.queue_free()
					foes.remove_at(j)
					refresh_hud()
				sound("hit")
				shot.queue_free()
				shots.remove_at(p)
				break
	for j in range(bolts.size()-1,-1,-1):
		var b: Dictionary = bolts[j]
		var n: Node3D = b.node
		n.position += b.velocity*dt
		if safe == 0 and near_ship(n.position,0.58,0.46):
			lose_ship()
			break
		if n.position.z>12 or absf(n.position.x)>11:
			n.queue_free()
			bolts.remove_at(j)
	if safe==0 and playing:
		for e in foes:
			if e.node.visible and near_ship(e.node.position,0.77,0.64):
				lose_ship()
				break
	for j in range(sparks.size()-1,-1,-1):
		var p: Dictionary = sparks[j]
		p.life -= dt
		p.node.position += p.velocity*dt
		p.node.scale = Vector3.ONE * maxf(0.05,p.life*4)
		if p.life<=0:
			p.node.queue_free()
			sparks.remove_at(j)
	if foes.is_empty() and playing:
		clear_time += dt
		if clear_time>0.75:
			wave += 1
			spawn_wave()
			refresh_hud()

static func hit_value(kind: int, in_flight: bool, escorts: int = 0) -> int:
	if kind==0 and in_flight:
		return 400 << clampi(escorts,0,2)
	return FLIGHT_POINTS[kind] if in_flight else STANDBY_POINTS[kind]

func update_foe(e: Dictionary) -> void:
	var n: Node3D = e.node
	var age := wave_time-float(e.entry)
	if age < 0: return
	n.show()
	var side := -1.0 if int(e.id)%2 else 1.0
	var a := clampf(age/0.95,0,1)
	var k := smoothstep(0,1,a)
	var tx := (float(e.col)-float(ROW_SIZE[e.row]-1)*0.5)*1.46+sin(wave_time*1.9)*0.85
	var tz := -8.2+float(e.row)*1.15
	n.position = Vector3(tx+(1-k)*side*8.8+sin(a*PI)*side*2.6,sin(a*PI)*1.2,tz-(1-k)*8.0+sin(a*PI)*3.3)
	var cycle := maxf(8.5,15.0-float(wave)*0.85)
	var d := fposmod(wave_time + float(e.id)*0.96,cycle)-4.25
	e.settled = a>=1.0
	e.dive = e.settled and wave_time>10.2 and d>=0 and d<1.8
	if e.dive:
		var q := d/1.8
		n.position.x += sin(TAU*q)*3.2*side
		n.position.z += pow(sin(PI*q),2.0)*15.0
		n.position.y += sin(PI*q)*1.4
		n.rotation.z = sin(TAU*q)*0.41
		if d>=0.58 and not e.get("emitted",false):
			e.emitted = true
			var bolt := box(actors,n.position,Vector3(0.15,0.15,0.42),PINK,1.15)
			bolts.append({"node":bolt,"velocity":Vector3(clampf(x-n.position.x,-4,4),0,12.6)})
	else:
		n.rotation.z = 0
		e.emitted = false

func near_ship(p: Vector3, dx: float, dz: float) -> bool:
	return absf(p.x-x)<dx and absf(p.z-PLAYER_Z)<dz

func lose_ship() -> void:
	lives -= 1
	safe = 1.7
	burst(ship.position,BLUE,12)
	sound("lose")
	for b in bolts: b.node.queue_free()
	bolts.clear()
	refresh_hud()
	if lives<=0:
		playing = false
		ship.hide()
		show_intermission("GAME OVER","%d points  /  Press ENTER to retry" % score)

func burst(at: Vector3, tint: Color, count: int) -> void:
	for i in count:
		var a := TAU*float(i)/float(count)
		var p := box(actors,at,Vector3.ONE*0.18,tint,0.9)
		sparks.append({"node":p,"life":0.28,"velocity":Vector3(cos(a),0.22,sin(a))*3.3})

func trace_stage1() -> void:
	start_run()
	# Stable 60 Hz, no-input trace; camera and rendering do not enter the record.
	for frame in 721:
		if frame%6==0:
			var snapshot := []
			for e in foes:
				var n: Node3D = e.node
				if n.visible:
					snapshot.append([e.id,e.kind,snappedf(n.position.x,0.001),snappedf(n.position.z,0.001),e.get("settled",false),e.dive])
			print(JSON.stringify({"frame":frame,"ship_x":x,"score":score,"lives":lives,"enemies":snapshot}))
		if playing: simulate(1.0/60.0,0)
	get_tree().quit()

func smoke() -> void:
	start_run()
	assert(playing and foes.size()==40 and lives==3 and ship.get_child_count()>5)
	assert(camera.projection == Camera3D.PROJECTION_ORTHOGONAL)
	assert(camera.is_position_in_frustum(Vector3(8.8,0,8.7)))
	assert(camera.is_position_in_frustum(Vector3(-8.8,0,-9)))
	for i in 90: simulate(1.0/60.0,2 if i < 60 else 1)
	assert(x < WIDTH and x > 0)
	var reached_score := false
	assert(hit_value(0,false)==150 and hit_value(0,true,2)==1600)
	assert(hit_value(1,false)==80 and hit_value(1,true)==160)
	assert(hit_value(2,false)==50 and hit_value(2,true)==100)
	simulate(1.0/60.0,4)
	simulate(1.0/60.0,4)
	assert(shots.size()==1)
	simulate(1.0/60.0,0)
	simulate(1.0/60.0,4)
	assert(shots.size()==2)
	for i in 7200:
		if not playing: break
		simulate(1.0/60.0,(4 if i%9==0 else 0)|(1 if i%180<90 else 2))
		if score>0: reached_score = true
	assert(reached_score and best>0)
	flat_view = false
	place_camera()
	assert(camera.position.z>10.0)
	start_run()
	for e in foes: e.node.queue_free()
	foes.clear()
	for i in 50: simulate(1.0/60.0,0)
	assert(wave==2 and foes.size()==40)
	for i in 3: lose_ship()
	assert(not playing and center_title.text=="GAME OVER")
	print("GALAGA STUDY PASS: 40 enemies, scoring, two shots, movement, wave advance, camera and game over")
	get_tree().quit()
