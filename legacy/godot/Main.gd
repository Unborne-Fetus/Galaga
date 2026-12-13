extends Node3D

const ArcadeRenderer = preload("res://ArcadeGraphics.gd")
const RELEASES_URL := "https://github.com/Unborne-Fetus/Galaga/releases"

const MINT := Color("#89ffe0")
const BLUE := Color("#45adff")
const AMBER := Color("#ffd082")
const PINK := Color("#ff678b")
const VIOLET := Color("#9a85ff")
const METAL := Color("#22618c")
const PLAYER_Z := 8.7
const WORLD_PER_PIXEL := 1.46 / 16.0
const WIDTH := 104.0 * WORLD_PER_PIXEL
const DOUBLE_SPACING := 15.0 * WORLD_PER_PIXEL
# Namco arcade raster: 384 x 264 clocks at 18.432 MHz / 3.
const FRAME_SECONDS := (384.0 * 264.0) / 6144000.0
# Bottom two rows: 20 bees. Middle two: 16 butterflies. Top: 4 bosses.
# Presentation intervals: not claimed to be original board frame counts.
const INTRO_FRAMES := 90
const READY_FRAMES := 72
const GAME_OVER_FRAMES := 96
const RESULTS_FRAMES := 300
const INITIALS_FRAMES := 1212
const INITIALS_REPEAT_FRAMES := 8
const IDLE_CYCLE_FRAMES := 720
const ROW_SIZE := [4, 8, 8, 10, 10]
const ROW_PIXEL_Y := [44,60,72,84,96]
# Object slots by home row, then the five launch convoys (interleaved pairs).
const BOARD_HOME_IDS := [
	[0x30,0x34,0x36,0x32],
	[0x40,0x48,0x50,0x58,0x5a,0x52,0x4a,0x42],
	[0x44,0x4c,0x54,0x5c,0x5e,0x56,0x4e,0x46],
	[0x08,0x10,0x18,0x20,0x28,0x2a,0x22,0x1a,0x12,0x0a],
	[0x0c,0x14,0x1c,0x24,0x2c,0x2e,0x26,0x1e,0x16,0x0e],
]
const CONVOY_ORDER := [
	[0x58,0x28,0x5a,0x2a,0x5c,0x2c,0x5e,0x2e],
	[0x30,0x50,0x34,0x52,0x36,0x54,0x32,0x56],
	[0x42,0x4a,0x46,0x4e,0x40,0x48,0x44,0x4c],
	[0x1a,0x22,0x1e,0x26,0x20,0x18,0x24,0x1c],
	[0x08,0x10,0x0c,0x14,0x12,0x0a,0x16,0x0e],
]

static func convoy_slot(board_id: int) -> Vector2i:
	for group in CONVOY_ORDER.size():
		var slot: int = CONVOY_ORDER[group].find(board_id)
		if slot>=0: return Vector2i(group,slot)
	return Vector2i(-1,-1)
const STANDBY_POINTS := [150, 80, 50]
const FLIGHT_POINTS := [400, 160, 100]
var arcade: Node2D
var arcade_loader: PanelContainer
var arcade_status: Label
var arcade_bursts: Array[Dictionary] = []
var ship: Node3D
var wingman: Node3D
var beam: MeshInstance3D
var prisoner: Node3D
var captive_id := -1
var beam_id := -1
var beam_center := 0.0
var captor_chance_at := 14.0
var capture_time := 0.0
var rescue_time := 0.0
var rescue_origin := Vector3.ZERO
var escaping := false
var dual := false
var challenge_hits := 0
var challenge_group_hits := [0,0,0,0,0]
var challenge_total := 0
var challenge_result := -1.0
var challenge_intro := 0.0
var shots_fired := 0
var hits_landed := 0
var next_bonus := 20000
var actors: Node3D
var camera: Camera3D
var score_label: Label
var state_label: Label
var center_panel: PanelContainer
var center_title: Label
var center_note: Label
var start_button: Button
var shots: Array[Dictionary] = []
var bolts: Array[Dictionary] = []
var foes: Array[Dictionary] = []
var sparks: Array[Dictionary] = []
var t := 0.0
var angle := 0.0
var frame_debt := 0.0
var wave_time := 0.0
var x := 0.0
var score := 0
var lives := 3
var wave := 1
var best := 20000
var high_scores: Array[Dictionary] = [
	{"score":20000,"name":"E.E"}, {"score":20000,"name":"R.R"},
	{"score":20000,"name":"O.O"}, {"score":20000,"name":"C.C"},
	{"score":20000,"name":"S.S"},
]
var score_rank := -1
var initials := "AAA"
var initial_slot := 0
var initials_previous := 0
var initials_move_delay := 0
var idle_frames := 0
var previous_input := 0
var step_latch := false
var safe := 0.0
var playing := false
var clear_time := 0.0
var flat_view := true
var touch_mask := 0
var materials: Dictionary = {}
const CabinetPhase = preload("res://ArcadeCabinetPhase.gd").Phase
var cabinet_phase := CabinetPhase.IDLE
var phase_frames := 0
var cabinet_frames := 0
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
	elif "--cabinet-smoke" in OS.get_cmdline_user_args():
		call_deferred("smoke_cabinet")
	elif "--graphics-smoke" in OS.get_cmdline_user_args():
		call_deferred("smoke_graphics")
	else:
		install_arcade_display()
		# No invented soundtrack in the original-graphics mode.
		show_intermission("GALAGA", "Push start button")

func build_version() -> String:
	return str(ProjectSettings.get_setting("application/config/version"))

func check_for_updates() -> void:
	if OS.shell_open(RELEASES_URL) != OK and is_instance_valid(arcade_status) and arcade_loader.visible:
		arcade_status.text = "Open github.com/Unborne-Fetus/Galaga/releases in your browser."

func install_arcade_display(remembered: bool = true) -> void:
	get_window().title = "Galaga | v%s | F1: Updates | F2: Options" % build_version()
	get_viewport().disable_3d = true
	var layer := CanvasLayer.new()
	layer.layer = 10
	add_child(layer)
	var root := Control.new()
	layer.add_child(root)
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var black := ColorRect.new()
	black.color = Color.BLACK
	root.add_child(black)
	black.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var raster := SubViewport.new()
	raster.size = Vector2i(224,288)
	raster.disable_3d = true
	raster.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(raster)
	arcade = ArcadeRenderer.new()
	arcade.game = self
	raster.add_child(arcade)
	var display := TextureRect.new()
	display.texture = raster.get_texture()
	display.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	display.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	display.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	root.add_child(display)
	display.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	arcade_loader = PanelContainer.new()
	center.add_child(arcade_loader)
	arcade_loader.add_theme_stylebox_override("panel",panel_style(Color("#101522"),Color("#7195ad")))
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation",12)
	arcade_loader.add_child(col)
	add_label(col,"GALAGA OPTIONS",17,MINT,HORIZONTAL_ALIGNMENT_CENTER)
	arcade_status = add_label(col,"Built-in graphics are ready. An original arcade ZIP is optional.",14,Color("#d4e3f1"),HORIZONTAL_ALIGNMENT_CENTER)
	var select := Button.new()
	select.text = "Load original arcade graphics"
	col.add_child(select)
	var updates := Button.new()
	updates.name = "CheckForUpdates"
	updates.text = "Check for updates"
	updates.pressed.connect(check_for_updates)
	col.add_child(updates)
	add_label(col,"v"+build_version(),12,Color("#9eb0c2"),HORIZONTAL_ALIGNMENT_CENTER)
	var use_builtin := Button.new()
	use_builtin.text = "Use built-in graphics"
	use_builtin.pressed.connect(func():
		arcade.use_builtin()
		var config := ConfigFile.new()
		config.save("user://arcade-graphics.cfg")
		arcade_loader.hide()
	)
	col.add_child(use_builtin)
	var close := Button.new()
	close.text = "Back to game"
	close.pressed.connect(arcade_loader.hide)
	col.add_child(close)
	arcade_loader.hide()
	var dialog := FileDialog.new()
	dialog.file_mode = FileDialog.FILE_MODE_OPEN_FILE
	dialog.access = FileDialog.ACCESS_FILESYSTEM
	dialog.use_native_dialog = true
	dialog.filters = PackedStringArray(["*.zip ; Galaga arcade ZIP"])
	add_child(dialog)
	select.pressed.connect(func(): dialog.popup_centered_ratio(0.7))
	dialog.file_selected.connect(open_arcade_archive)
	var settings := ConfigFile.new()
	if remembered and settings.load("user://arcade-graphics.cfg")==OK:
		var recent := str(settings.get_value("graphics","archive",""))
		if not recent.is_empty() and FileAccess.file_exists(recent):
			open_arcade_archive(recent)
			if not arcade.loaded:
				arcade_status.text = "Saved graphics could not be read. Built-in graphics are ready."

func open_arcade_archive(path: String, remember: bool = true) -> void:
	var issue: String = arcade.load_archive(path)
	if not issue.is_empty():
		arcade_status.text = issue
		return
	arcade_loader.hide()
	if not remember: return
	var settings := ConfigFile.new()
	settings.set_value("graphics","archive",path)
	settings.save("user://arcade-graphics.cfg")

func smoke_graphics() -> void:
	install_arcade_display(false)
	assert(not build_version().is_empty())
	assert(get_window().title == "Galaga | v%s | F1: Updates | F2: Options" % build_version())
	var updates: Button = arcade_loader.find_child("CheckForUpdates",true,false)
	assert(updates.text=="Check for updates" and updates.pressed.is_connected(check_for_updates))
	assert(RELEASES_URL == "https://github.com/Unborne-Fetus/Galaga/releases")
	assert(get_viewport().disable_3d and arcade.get_viewport().size==Vector2i(224,288))
	assert(arcade.stars.size()==256 and not arcade.loaded)
	var builtin_ship: Image = arcade.texture_for(0x06,9,true).get_image()
	assert(builtin_ship.get_size()==Vector2i(16,16) and builtin_ship.get_pixel(7,6).a==1.0)
	assert(arcade.texture_for(10,3,false).get_image().get_pixel(2,0).a==1.0)
	assert(not arcade.load_archive("res://missing.zip").is_empty())
	var fixture := PackedByteArray()
	fixture.resize(8192)
	fixture[7] = 0x88
	assert(ArcadeRenderer.pixel_pen(fixture,0,8,0,true)==3)
	assert(ArcadeRenderer.pixel_pen(fixture,0,0,0,true)==0)
	fixture[15] = 0x08
	assert(ArcadeRenderer.pixel_pen(fixture,0,0,0,false)==1)
	assert(ArcadeRenderer.decode_color(0)==Color.BLACK)
	assert(ArcadeRenderer.decode_color(255)==Color.WHITE)
	assert(ArcadeRenderer.star_color(63)==Color8(222,222,255))
	assert(ArcadeRenderer.star_color(0)==Color.BLACK)
	assert(ArcadeRenderer.digest("abc".to_utf8_buffer())=="a9993e364706816aba3e25717850c26c9cd0d89d")
	assert(ArcadeRenderer.screen_point(Vector3(0,0,PLAYER_Z))==Vector2(112,265))
	var path := "user://arcade-import-smoke.zip"
	var fake_download := FileAccess.open(path,FileAccess.WRITE)
	assert(fake_download != null)
	fake_download.store_string("Download failed")
	fake_download.close()
	assert(arcade.load_archive(path).contains("not a ZIP"))
	var zip := ZIPPacker.new()
	assert(zip.open(path)==OK and zip.start_file("Galaga (Europe).nes")==OK)
	assert(zip.write_file(PackedByteArray([78,69,83,26]))==OK and zip.close_file()==OK and zip.close()==OK)
	assert(arcade.load_archive(path).contains("console ROM"))
	assert(zip.open(path)==OK and zip.start_file("roms/gg1_9.4l")==OK)
	assert(zip.write_file(fixture)==OK and zip.close_file()==OK and zip.close()==OK)
	assert(arcade.load_archive(path).contains("Missing original graphics chip"))
	assert(zip.open(path)==OK)
	for name in ArcadeRenderer.FILES:
		assert(zip.start_file("roms/"+name)==OK)
		assert(zip.write_file(fixture.slice(0,ArcadeRenderer.FILES[name][0]))==OK and zip.close_file()==OK)
	assert(zip.close()==OK)
	assert(arcade.load_archive(path).contains("does not match") and not arcade.loaded)
	assert(DirAccess.remove_absolute(ProjectSettings.globalize_path(path))==OK)
	assert(ArcadeRenderer.stage_tokens(4)==[0x36,0x36,0x36,0x36])
	assert(ArcadeRenderer.stage_tokens(9)==[0x38,0x36,0x36,0x36,0x36])
	assert(ArcadeRenderer.stage_tokens(40)==[0x42,0x44,0x3a,0x3c])
	assert(ArcadeRenderer.stage_tokens(195)==[0x46,0x48,0x46,0x48,0x46,0x48,0x42,0x44,0x3a,0x3c,0x38])
	arcade.sprites = fixture
	arcade.chars = fixture.slice(0,4096)
	arcade.sprite_lut.resize(256)
	arcade.char_lut.resize(256)
	arcade.sprite_lut[3] = 4
	arcade.colors.resize(32)
	arcade.colors[4] = Color.RED
	assert(arcade.decode_tile(0,0,true).get_pixel(8,0)==Color.RED)
	arcade.sprite_lut[3] = 15
	assert(arcade.decode_tile(0,0,true).get_pixel(8,0).a==0)
	arcade.loaded = true
	start_run()
	simulate(FRAME_SECONDS,4)
	await get_tree().process_frame
	await get_tree().process_frame
	assert(not arcade_loader.visible)
	print("ARCADE GRAPHICS PASS: native raster, sprite and tile bit order, PROM palette, star register and original-file gate")
	get_tree().quit()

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

func invader(kind: int, tint: Color) -> Node3D:
	var n := Node3D.new()
	actors.add_child(n)
	var shell := Color("#142849")
	if kind==0:
		var shell_cap := crystal(n,Vector3(0,0,-0.08),0.47,0.94,tint,0.24)
		shell_cap.rotation.x = PI/2
		for side in [-1.0,1.0]:
			var fin := box(n,Vector3(side*0.54,0.0,0.06),Vector3(0.34,0.16,0.66),tint,0.17)
			fin.rotation.y = side*-0.32
			box(n,Vector3(side*0.28,0.14,-0.23),Vector3(0.2,0.11,0.28),MINT,0.68)
		box(n,Vector3(0,0.12,0.22),Vector3(0.27,0.12,0.5),shell)
	elif kind==1:
		box(n,Vector3(0,0.06,-0.08),Vector3(0.28,0.26,0.67),shell)
		for side in [-1.0,1.0]:
			var wing := crystal(n,Vector3(side*0.40,0,0.01),0.39,0.77,tint,0.24)
			wing.rotation = Vector3(PI/2,side*0.62,0)
			wing.scale.z = 0.34
			box(n,Vector3(side*0.46,0.12,0.10),Vector3(0.24,0.12,0.20),AMBER,0.4)
		box(n,Vector3(0,0.22,0.13),Vector3(0.12,0.11,0.25),PINK,0.58)
	else:
		var shell_cap := crystal(n,Vector3(0,0,-0.06),0.32,0.72,tint,0.18)
		shell_cap.rotation.x = PI/2
		for side in [-1.0,1.0]:
			var w := box(n,Vector3(side*0.34,0.0,0.02),Vector3(0.19,0.11,0.45),Color("#579aff"),0.22)
			w.rotation.y = side*0.35
		box(n,Vector3(0,0.12,0.11),Vector3(0.19,0.15,0.33),AMBER,0.62)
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
	wingman = hull(self,false,BLUE)
	wingman.scale = ship.scale
	wingman.hide()
	prisoner = hull(self,false,PINK)
	prisoner.hide()
	var cone := CylinderMesh.new()
	cone.height = 1.0
	cone.top_radius = 0.12
	cone.bottom_radius = 1.5
	cone.radial_segments = 12
	beam = part(self,cone,Vector3.ZERO,MINT)
	var transparent := StandardMaterial3D.new()
	transparent.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	transparent.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	transparent.albedo_color = Color(0.30,1.0,0.74,0.31)
	beam.material_override = transparent
	beam.hide()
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
	start_button = start
	start.text = "LAUNCH"
	start.focus_mode = Control.FOCUS_NONE
	start.add_theme_font_size_override("font_size",19)
	start.add_theme_stylebox_override("normal",panel_style(Color("#153e4e"),Color("#68d2cf")))
	start.pressed.connect(start_run)
	stack.add_child(start)
	refresh_hud()

func show_intermission(title: String, note: String) -> void:
	start_button.show()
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

func _input(event: InputEvent) -> void:
	if not is_instance_valid(arcade) or not event is InputEventKey or not event.pressed or event.echo:
		return
	if event.physical_keycode == KEY_F1:
		check_for_updates()
		get_viewport().set_input_as_handled()
	elif event.physical_keycode == KEY_F2 and cabinet_phase == CabinetPhase.IDLE:
		arcade_loader.visible = not arcade_loader.visible
		get_viewport().set_input_as_handled()
	elif event.physical_keycode == KEY_ESCAPE and arcade_loader.visible:
		arcade_loader.hide()
		get_viewport().set_input_as_handled()

func _unhandled_input(event: InputEvent) -> void:
	var wants_start := false
	if event is InputEventKey and event.pressed and not event.echo:
		wants_start = event.physical_keycode == KEY_ENTER or event.physical_keycode == KEY_KP_ENTER
		if event.physical_keycode == KEY_ESCAPE and playing:
			playing = false
			go_idle()
			ship.hide()
			wingman.hide()
			beam.hide()
			prisoner.hide()
			show_intermission("SORTIE ENDED","Press ENTER to start a fresh run")
	elif event is InputEventJoypadButton and event.pressed:
		wants_start = event.button_index == JOY_BUTTON_START
	if wants_start and cabinet_phase == CabinetPhase.IDLE and is_instance_valid(arcade) and not arcade_loader.visible:
		start_run(true)
		get_viewport().set_input_as_handled()

func start_run(show_intro: bool = false) -> void:
	for n in actors.get_children(): n.queue_free()
	foes.clear()
	shots.clear()
	bolts.clear()
	sparks.clear()
	arcade_bursts.clear()
	t = 0
	cabinet_frames = 0
	idle_frames = 0
	score_rank = -1
	cabinet_phase = CabinetPhase.INTRO if show_intro else CabinetPhase.PLAY
	phase_frames = INTRO_FRAMES if show_intro else 0
	frame_debt = 0
	x = 0
	wave = 1
	score = 0
	lives = 3
	dual = false
	captive_id = -1
	beam_id = -1
	beam_center = 0.0
	captor_chance_at = 14.0
	capture_time = 0
	rescue_time = 0
	challenge_hits = 0
	challenge_group_hits = [0,0,0,0,0]
	challenge_total = 0
	challenge_result = -1
	challenge_intro = 0
	shots_fired = 0
	hits_landed = 0
	next_bonus = 20000
	escaping = false
	prisoner.hide()
	wingman.hide()
	beam.hide()
	previous_input = 0
	step_latch = false
	safe = 0
	ship.visible = not show_intro
	ship.position.x = 0
	playing = true
	center_panel.hide()
	start_button.show()
	spawn_wave()
	refresh_hud()

func spawn_wave() -> void:
	wave_time = 0
	clear_time = 0
	captor_chance_at = 14.0
	beam_id = -1
	beam.hide()
	challenge_result = -1
	challenge_intro = 0
	challenge_hits = 0
	challenge_group_hits = [0,0,0,0,0]
	challenge_total = 0
	if is_challenge():
		spawn_challenge()
		return
	var index := 0
	for row in ROW_SIZE.size():
		for col in ROW_SIZE[row]:
			var kind := 0 if row == 0 else 1 if row < 3 else 2
			var tint := Color("#53d176") if kind==0 else Color("#ea5263") if kind==1 else Color("#487bff")
			var n := invader(kind,tint)
			n.scale = Vector3.ONE * (1.05 if kind==0 else 0.88)
			n.position = Vector3(0,0,-19)
			n.hide()
			var board_id: int = BOARD_HOME_IDS[row][col]
			var launch := convoy_slot(board_id)
			var stagger: int = launch.y/2 if wave==1 and launch.x==0 else launch.y
			var entry := float(launch.x)*1.92+float(stagger)*8.0*FRAME_SECONDS
			var side := -1.0 if (launch.y%2==1 if wave==1 and launch.x==0 else launch.x in [2,3]) else 1.0
			foes.append({"node":n,"id":index,"board_id":board_id,"row":row,"col":col,"kind":kind,"hp":2 if kind==0 else 1,"dive":false,"color":tint,"group":launch.x,"entry":entry,"entry_side":side})
			index += 1
	sound("wave")

func is_challenge() -> bool:
	return wave>=3 and wave%4==3

# Board tables at d_challg_stg_dat and d_290E in gg1-3.2m.
# The route IDs select the original entrance side and pair cadence here;
# the actual path curves are still approximations.
const CHALLENGE_ROUTES := [
	[0x06,0xc6,0x07,0x07,0x47,0x47,0x46,0x46,0x06,0x06],
	[0x08,0xc8,0x09,0xc9,0x09,0xc9,0x48,0x48,0x08,0x08],
	[0x0a,0x4a,0x0b,0xcb,0x0b,0xcb,0x0a,0x4a,0x16,0x56],
	[0x0c,0xcc,0x0d,0x0d,0x4d,0x4d,0x0c,0xcc,0x17,0xd7],
	[0x0e,0x0e,0x0f,0x0f,0x4f,0x4f,0x0e,0x0e,0x4e,0x4e],
	[0x10,0x10,0x11,0xd1,0x11,0xd1,0x50,0x50,0x10,0x10],
	[0x12,0x12,0x13,0x13,0x53,0x53,0x52,0x52,0x12,0x12],
	[0x14,0xd4,0x15,0x15,0x55,0x55,0x14,0xd4,0x14,0xd4],
]
const CHALLENGE_APPEARANCE := [0x1b,0x12,0x6a,0x5d,0x72,0x66,0x54,0x7a]

static func challenge_setup(stage: int, slot: int) -> Vector3i:
	var index := (stage>>2)&7
	# The second convoy alternates four green bosses and four common targets.
	var art: int = 0x08 if slot/8==1 and slot%2==0 else CHALLENGE_APPEARANCE[index]
	var routes: Array = CHALLENGE_ROUTES[index]
	return Vector3i(art&0x78,art&7,routes[2*(slot/8)+slot%2])

func spawn_challenge() -> void:
	challenge_intro = 1.1
	center_title.text = "CHALLENGING STAGE"
	center_note.text = "40 targets  /  No enemy fire"
	start_button.hide()
	center_panel.show()
	for i in 40:
		var setup := challenge_setup(wave,i)
		var kind := 0 if setup.x==8 else 2
		var tint := Color("#53d176") if kind==0 else Color("#487bff")
		var n := invader(kind,tint)
		n.scale = Vector3.ONE * 0.88
		n.hide()
		var pair_gap := 8.0*FRAME_SECONDS
		var paired: bool = (CHALLENGE_ROUTES[(wave>>2)&7][2*(i/8)+1]&0x80)!=0
		var arrival: float = (i%8)/2 * pair_gap if paired else (i%8)*pair_gap
		foes.append({"node":n,"id":i,"kind":kind,"hp":2 if kind==0 else 1,"dive":true,"color":tint,"entry":1.12+float(i/8)*4.0+arrival,"art_code":setup.x,"art_palette":setup.y,"route":setup.z&0x7f})
	sound("wave")

func challenge_path(group: int, route: int, q: float) -> Vector3:
	var side := -1.0 if route&0x40 else 1.0
	var index := group
	var spread := float(index%3)
	var a := Vector3(side*12,0,-9+spread)
	var b := Vector3(side*(-10),1.1,-4.1+spread)
	var c := Vector3(side*9,0,8-2*spread)
	var d := Vector3(-side*12,0,-10+index%2)
	if index==2 or index==4:
		var mid := Vector3(-side*3,0.7,1.3 if index==2 else -0.7)
		if q<0.55:
			return a.bezier_interpolate(Vector3(side*2,1.0,-11),Vector3(-side*8,0,4.4),mid,q/0.55)
		return mid.bezier_interpolate(Vector3(side*8,1.4,-4),Vector3(-side*4,0,8),d,(q-0.55)/0.45)
	return a.bezier_interpolate(b,c,d,q)

func update_challenge() -> void:
	for i in range(foes.size()-1,-1,-1):
		var e: Dictionary = foes[i]
		var q := (wave_time-float(e.entry))/2.45
		if q<0: continue
		if q>1:
			e.node.queue_free()
			foes.remove_at(i)
			challenge_total += 1
			continue
		e.node.show()
		e.node.position = challenge_path(int(e.id)/8,int(e.route),q)
		var tangent: Vector3 = challenge_path(int(e.id)/8,int(e.route),minf(1.0,q+0.018))-e.node.position
		if tangent.length_squared()>0.00001:
			e.node.rotation.y = atan2(tangent.x,tangent.z)
			e.facing = Vector2(tangent.x,tangent.z)
	if challenge_total==40 and challenge_result<0:
		var bonus := challenge_bonus(challenge_hits)
		add_points(bonus)
		challenge_result = 2.8
		center_title.text = "PERFECT" if challenge_hits==40 else "CHALLENGING STAGE"
		center_note.text = "%02d / 40   •   BONUS %d" % [challenge_hits,bonus]
		start_button.hide()
		center_panel.show()

static func convoy_bonus(stage: int) -> int:
	return [1000,1500,2000,3000][mini(3,stage/8)]

func record_challenge_hit(group: int) -> void:
	challenge_hits += 1
	challenge_total += 1
	challenge_group_hits[group] += 1
	if challenge_group_hits[group]==8:
		add_points(convoy_bonus(wave))

static func challenge_bonus(hit_count: int) -> int:
	return 10000 if hit_count==40 else 100*hit_count

func add_points(points: int) -> void:
	score += points
	best = maxi(best,score)
	while score>=next_bonus:
		lives += 1
		next_bonus = 70000 if next_bonus==20000 else next_bonus+70000
	refresh_hud()

func key_mask() -> int:
	var mask := 0
	var pads := Input.get_connected_joypads()
	var h := 0.0 if pads.is_empty() else Input.get_joy_axis(pads[0],JOY_AXIS_LEFT_X)
	if Input.is_physical_key_pressed(KEY_LEFT) or Input.is_physical_key_pressed(KEY_A) or h < -0.42 or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_DPAD_LEFT)): mask |= 1
	if Input.is_physical_key_pressed(KEY_RIGHT) or Input.is_physical_key_pressed(KEY_D) or h > 0.42 or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_DPAD_RIGHT)): mask |= 2
	if Input.is_physical_key_pressed(KEY_SPACE) or (not pads.is_empty() and Input.is_joy_button_pressed(pads[0],JOY_BUTTON_A)): mask |= 4
	return mask

func _physics_process(dt: float) -> void:
	if not is_instance_valid(arcade): return
	frame_debt += minf(dt,0.1)
	while frame_debt >= FRAME_SECONDS:
		frame_debt -= FRAME_SECONDS
		tick_cabinet(key_mask())

func tick_cabinet(mask: int) -> void:
	cabinet_frames += 1
	if cabinet_phase == CabinetPhase.PLAY:
		simulate(FRAME_SECONDS,mask)
	elif cabinet_phase == CabinetPhase.IDLE:
		idle_frames += 1
	elif cabinet_phase == CabinetPhase.INITIALS:
		tick_initials(mask)
	elif phase_frames > 0:
		phase_frames -= 1
		if phase_frames == 0:
			match cabinet_phase:
				CabinetPhase.INTRO, CabinetPhase.READY:
					cabinet_phase = CabinetPhase.PLAY
					# A held button cannot fire before gameplay resumes.
					previous_input = mask
					ship.show()
				CabinetPhase.GAME_OVER:
					cabinet_phase = CabinetPhase.RESULTS
					phase_frames = RESULTS_FRAMES
				CabinetPhase.RESULTS:
					begin_initials(mask)

func go_idle() -> void:
	cabinet_phase = CabinetPhase.IDLE
	phase_frames = 0
	idle_frames = 0

func begin_initials(mask: int) -> void:
	score_rank = -1
	for i in high_scores.size():
		if score > int(high_scores[i].score):
			score_rank = i
			break
	if score_rank < 0:
		go_idle()
		return
	high_scores.insert(score_rank,{"score":score,"name":"   "})
	high_scores.pop_back()
	initials = "AAA"
	initial_slot = 0
	initials_previous = mask
	initials_move_delay = 0
	cabinet_phase = CabinetPhase.INITIALS
	phase_frames = INITIALS_FRAMES

func tick_initials(mask: int) -> void:
	var edge := mask & ~initials_previous
	initials_previous = mask
	phase_frames -= 1
	var direction := (1 if mask&2 else 0)-(1 if mask&1 else 0)
	initials_move_delay = maxi(0,initials_move_delay-1)
	if direction==0:
		initials_move_delay = 0
	elif initials_move_delay==0 or (edge&3)!=0:
		var letter := char(65+posmod(initials.unicode_at(initial_slot)-65+direction,26))
		initials = initials.substr(0,initial_slot)+letter+initials.substr(initial_slot+1)
		initials_move_delay = INITIALS_REPEAT_FRAMES
	if edge&4:
		initial_slot += 1
		high_scores[score_rank].name = initials.substr(0,initial_slot).rpad(3)
	if initial_slot==3 or phase_frames==0:
		# Cabinet timeout accepts the displayed letters, including defaults.
		high_scores[score_rank].name = initials
		go_idle()

func begin_ready() -> void:
	if not playing: return
	cabinet_phase = CabinetPhase.READY
	phase_frames = READY_FRAMES
	ship.hide()
	for shot in shots: shot.node.queue_free()
	shots.clear()
	for b in bolts: b.node.queue_free()
	bolts.clear()

func hit_ratio_tenths() -> int:
	return 0 if shots_fired==0 else roundi(float(hits_landed)*1000.0/float(shots_fired))

func expire_hit_volley(index: int) -> void:
	var id: int = shots[index].get("volley",-1)
	for j in range(shots.size()-1,-1,-1):
		if j==index or (id>=0 and shots[j].get("volley",-1)==id):
			shots[j].node.queue_free()
			shots.remove_at(j)

func active_volleys() -> int:
	var ids := {}
	for shot in shots: ids[shot.get("volley",-1)] = true
	return ids.size()

func simulate(dt: float, mask: int) -> void:
	t += dt
	wave_time += dt
	if challenge_intro>0.0:
		challenge_intro = maxf(0.0,challenge_intro-dt)
		if challenge_intro==0.0:
			center_panel.hide()
			start_button.show()
	if challenge_result>=0:
		challenge_result -= dt
		if challenge_result<=0:
			center_panel.hide()
			start_button.show()
			advance_wave()
		return
	var move := (1 if mask&2 else 0)-(1 if mask&1 else 0)
	var capturing := capture_time>0.0
	if capturing:
		move = 0
	if move == 0:
		step_latch = false
	else:
		step_latch = not step_latch
		var dx := float(move)*(1.0 if step_latch else 2.0)
		x = clampf(x+dx*WORLD_PER_PIXEL,-WIDTH,87.0*WORLD_PER_PIXEL if dual else WIDTH)
	angle = lerpf(angle,-float(move)*0.29,minf(1.0,dt*14.0))
	ship.position.x = x
	ship.rotation.z = angle
	safe = maxf(0,safe-dt)
	ship.visible = not capturing and (safe == 0 or int(safe*14)%2==0)
	wingman.visible = dual and ship.visible
	wingman.position = ship.position+Vector3(DOUBLE_SPACING,0,0)
	wingman.rotation.z = ship.rotation.z
	if not capturing and (mask&4) and not (previous_input&4) and active_volleys()<2:
		# The board has two rocket slots. A paired rocket uses one slot and
		# increments the shot counter once, even though it draws two missiles.
		shots_fired += 1
		for side in (2 if dual else 1):
			var shot := box(actors,Vector3(x+float(side)*DOUBLE_SPACING,0.2,PLAYER_Z-0.75),Vector3(0.10,0.1,0.65),MINT,1.3)
			shots.append({"node":shot,"volley":shots_fired})
		sound("shot")
	previous_input = mask
	if is_challenge():
		update_challenge()
	else:
		for e in foes:
			update_foe(e)
		update_escorts()
		update_capture(dt)
	for p in range(shots.size()-1,-1,-1):
		if p>=shots.size(): continue
		var shot: Node3D = shots[p].node
		shot.position.z -= 27.0*dt
		if shot.position.z < -13:
			shot.queue_free()
			shots.remove_at(p)
			continue
		if not is_challenge() and check_prisoner_hit(shot.position):
			expire_hit_volley(p)
			continue
		for j in range(foes.size()-1,-1,-1):
			var e: Dictionary = foes[j]
			var n: Node3D = e.node
			if n.visible and absf(n.position.x-shot.position.x)<0.58 and absf(n.position.z-shot.position.z)<0.48:
				e.hp -= 1
				hits_landed += 1
				burst(n.position,e.color,6 if e.hp==0 else 3)
				if e.hp == 0:
					if is_challenge():
						record_challenge_hit(int(e.id)/8)
					else:
						add_points(hit_value(e.kind,e.dive or not e.get("settled",false), int(e.get("escorts",0))))
						on_enemy_defeated(e)
					n.queue_free()
					foes.remove_at(j)
				elif e.kind==0:
					for mesh in n.get_children():
						mesh.material_override = material(BLUE,0.24)
				sound("hit")
				expire_hit_volley(p)
				break
	for j in range(bolts.size()-1,-1,-1):
		var b: Dictionary = bolts[j]
		var n: Node3D = b.node
		n.position += b.velocity*dt
		if safe == 0 and not capturing and (near_ship(n.position,0.58,0.46) or near_wingman(n.position,0.58,0.46)):
			# Consume a projectile even if it only takes one half of a dual fighter.
			var hit_x := n.position.x
			n.queue_free()
			bolts.remove_at(j)
			lose_ship(hit_x)
			break
		if n.position.z>12 or absf(n.position.x)>11:
			n.queue_free()
			bolts.remove_at(j)
	if safe==0 and playing and not capturing and not is_challenge():
		for e in foes:
			if e.node.visible and (near_ship(e.node.position,0.77,0.64) or near_wingman(e.node.position,0.77,0.64)):
				lose_ship(e.node.position.x)
				break
	for i in range(arcade_bursts.size()-1,-1,-1):
		arcade_bursts[i].time -= dt
		if arcade_bursts[i].time<=0: arcade_bursts.remove_at(i)
	for j in range(sparks.size()-1,-1,-1):
		var p: Dictionary = sparks[j]
		p.life -= dt
		p.node.position += p.velocity*dt
		p.node.scale = Vector3.ONE * maxf(0.05,p.life*4)
		if p.life<=0:
			p.node.queue_free()
			sparks.remove_at(j)
	if not is_challenge() and foes.is_empty() and playing and rescue_time<=0.0:
		clear_time += dt
		if clear_time>0.75:
			advance_wave()

func advance_wave() -> void:
	for shot in shots: shot.node.queue_free()
	for b in bolts: b.node.queue_free()
	shots.clear()
	bolts.clear()
	captive_id = -1
	prisoner.hide()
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
	var previous := n.position
	n.show()
	var side := -1.0 if int(e.id)%2 else 1.0
	var a := clampf(age/0.95,0,1)
	var k := smoothstep(0,1,a)
	var tx := (float(e.col)-float(ROW_SIZE[e.row]-1)*0.5)*1.46+sin(wave_time*1.9)*0.85
	var tz := (float(ROW_PIXEL_Y[e.row])-154.51)/12.7
	var entry_side: float = e.entry_side if wave==1 else side
	n.position = Vector3(tx+(1-k)*entry_side*8.8+sin(a*PI)*entry_side*2.6,sin(a*PI)*1.2,tz-(1-k)*8.0+sin(a*PI)*3.3)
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
	var direction := n.position-previous
	if direction.length_squared()>0.00001:
		e.facing = Vector2(direction.x,direction.z)

func enemy_by_id(id: int) -> Dictionary:
	for e in foes:
		if int(e.id)==id: return e
	return {}

func update_escorts() -> void:
	for boss in foes:
		boss.escorts = 0
		if boss.kind!=0 or not boss.dive or boss.id==beam_id or boss.id==captive_id: continue
		var wing_index := 0
		for e in foes:
			if e.kind!=1 or int(e.row)!=1 or absf(float(e.col)-(2.0*float(boss.col)+0.5))>0.6 or not e.get("settled",false):
				continue
			e.dive = true
			e.node.position = boss.node.position+Vector3(-0.87 if int(e.col)%2==0 else 0.87,0.0,-0.8)
			e.node.rotation.z = boss.node.rotation.z
			wing_index += 1
		boss.escorts = wing_index

func update_capture(dt: float) -> void:
	if rescue_time>0:
		rescue_time = maxf(0,rescue_time-dt)
		var goal := Vector3(x+DOUBLE_SPACING,0,PLAYER_Z)
		prisoner.position = rescue_origin.lerp(goal,smoothstep(0,1,1.0-rescue_time/0.85))
		if rescue_time==0:
			dual = true
			prisoner.hide()
			wingman.show()
			x = minf(x,87.0*WORLD_PER_PIXEL)
			safe = maxf(safe,0.55)
		return
	if escaping:
		prisoner.position += Vector3(1.8,0,-8.2)*dt
		if prisoner.position.z<-13 or prisoner.position.x>11:
			escaping = false
			prisoner.hide()
		return
	var captured := enemy_by_id(captive_id)
	if not captured.is_empty():
		prisoner.show()
		var target: Vector3 = captured.node.position+Vector3(0.0,0.08,-0.79)
		if capture_time>0:
			capture_time = maxf(0,capture_time-dt)
			prisoner.position = Vector3(x,0,PLAYER_Z).lerp(target,smoothstep(0,1,1.0-capture_time/1.05))
			if capture_time<=0:
				lives -= 1
				x = 0.0
				safe = 1.45
				begin_ready()
				refresh_hud()
		else:
			prisoner.position = target
		return
	var candidate := enemy_by_id(beam_id)
	if candidate.is_empty() and wave_time>=captor_chance_at and not dual:
		for e in foes:
			if e.kind==0 and e.get("settled",false):
				candidate = e
				beam_id = e.id
				beam_center = clampf(x,-7.0,7.0)
				e.beam_start = wave_time
				break
		if candidate.is_empty(): captor_chance_at = wave_time+1.0
	if candidate.is_empty(): return
	var elapsed: float = wave_time-candidate.beam_start
	if elapsed>3.5:
		candidate.beam_start = -100.0
		beam_id = -1
		beam.hide()
		captor_chance_at = wave_time+15.0
		return
	var n: Node3D = candidate.node
	var hover := Vector3(beam_center,0.1,2.1)
	if elapsed<0.70:
		n.position = n.position.lerp(hover,smoothstep(0,0.70,elapsed))
	elif elapsed>2.62:
		n.position = hover.lerp(n.position,smoothstep(2.62,3.5,elapsed))
	else:
		n.position = hover
		n.rotation.z = 0
	candidate.dive = true
	beam.visible = elapsed>=0.74 and elapsed<=2.62
	if beam.visible:
		var length := (PLAYER_Z-hover.z)*smoothstep(0.74,1.20,elapsed)
		beam.position = hover+Vector3(0,-0.22,length*0.5)
		beam.rotation.x = -PI/2
		beam.scale = Vector3(0.82,maxf(length,0.08),0.82)
		if elapsed>=1.20 and absf(x-beam_center)<1.13 and safe<=0.0:
			if lives<=1:
				beam.hide()
				beam_id = -1
				captor_chance_at = wave_time+15.0
				lose_ship(x)
				return
			captive_id = beam_id
			beam_id = -1
			capture_time = 1.05
			prisoner.position = ship.position
			prisoner.show()
			beam.hide()
			for b in bolts: b.node.queue_free()
			bolts.clear()
			sound("lose")

func check_prisoner_hit(p: Vector3) -> bool:
	if captive_id<0 or capture_time>0.0 or not prisoner.visible: return false
	if absf(prisoner.position.x-p.x)>0.48 or absf(prisoner.position.z-p.z)>0.38: return false
	var owner := enemy_by_id(captive_id)
	add_points(1000 if owner.get("dive",false) else 500)
	burst(prisoner.position,PINK,8)
	hits_landed += 1
	captive_id = -1
	prisoner.hide()
	captor_chance_at = wave_time+15.0
	return true

func on_enemy_defeated(e: Dictionary) -> void:
	if e.id==beam_id:
		beam_id = -1
		beam.hide()
		captor_chance_at = wave_time+15.0
	if e.id!=captive_id: return
	captive_id = -1
	rescue_origin = prisoner.position
	if capture_time>0.0:
		capture_time = 0.0
		prisoner.hide()
		safe = 0.45
	elif e.dive:
		rescue_time = 0.85
		sound("wave")
	else:
		escaping = true
	captor_chance_at = wave_time+15.0

func near_ship(p: Vector3, dx: float, dz: float) -> bool:
	return absf(p.x-x)<dx and absf(p.z-PLAYER_Z)<dz

func near_wingman(p: Vector3, dx: float, dz: float) -> bool:
	return dual and absf(p.x-x-DOUBLE_SPACING)<dx and absf(p.z-PLAYER_Z)<dz

func lose_ship(hit_x: float = -100.0) -> void:
	if dual:
		dual = false
		wingman.hide()
		burst(Vector3(x if absf(hit_x-x)<absf(hit_x-x-DOUBLE_SPACING) else x+DOUBLE_SPACING,0,PLAYER_Z),BLUE,9)
		if absf(hit_x-x)<absf(hit_x-x-DOUBLE_SPACING): x += DOUBLE_SPACING
		safe = 0.45
		return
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
		wingman.hide()
		beam.hide()
		prisoner.hide()
		cabinet_phase = CabinetPhase.GAME_OVER
		phase_frames = GAME_OVER_FRAMES
		show_intermission("GAME OVER","%d points  /  Hit ratio %.1f%%" % [score,float(hit_ratio_tenths())/10.0])
	else:
		begin_ready()

func burst(at: Vector3, tint: Color, count: int) -> void:
	if is_instance_valid(arcade):
		arcade_bursts.append({"position":at,"time":0.27,"big":count>=9})
		return
	for i in count:
		var a := TAU*float(i)/float(count)
		var p := box(actors,at,Vector3.ONE*0.18,tint,0.9)
		sparks.append({"node":p,"life":0.28,"velocity":Vector3(cos(a),0.22,sin(a))*3.3})

func trace_stage1() -> void:
	start_run()
	# Fixed arcade raster cadence, no-input trace; camera and rendering do not enter the record.
	for frame in 721:
		if frame%6==0:
			var snapshot := []
			for e in foes:
				var n: Node3D = e.node
				if n.visible:
					snapshot.append([e.id,e.kind,snappedf(n.position.x,0.001),snappedf(n.position.z,0.001),e.get("settled",false),e.dive])
			print(JSON.stringify({"frame":frame,"ship_x":x,"score":score,"lives":lives,"enemies":snapshot}))
		if playing: simulate(FRAME_SECONDS,0)
	get_tree().quit()

func smoke() -> void:
	start_run()
	assert(playing and foes.size()==40 and lives==3 and ship.get_child_count()>5)
	var board_ids := {}
	var group_sizes := [0,0,0,0,0]
	var first_pair := 0
	for e in foes:
		assert(not board_ids.has(e.board_id))
		board_ids[e.board_id] = true
		group_sizes[e.group] += 1
		if e.entry==0.0:
			assert(e.board_id in [0x58,0x28])
			first_pair += 1
	assert(group_sizes==[8,8,8,8,8] and first_pair==2)
	assert(convoy_slot(0x30)==Vector2i(1,0) and convoy_slot(0x2e)==Vector2i(0,7))
	assert(camera.projection == Camera3D.PROJECTION_ORTHOGONAL)
	assert(camera.is_position_in_frustum(Vector3(8.8,0,8.7)))
	assert(camera.is_position_in_frustum(Vector3(-8.8,0,-9)))
	for i in 90: simulate(FRAME_SECONDS,2 if i < 60 else 1)
	assert(x < WIDTH and x > 0)
	var reached_score := false
	assert(hit_value(0,false)==150 and hit_value(0,true,2)==1600)
	assert(hit_value(1,false)==80 and hit_value(1,true)==160)
	assert(hit_value(2,false)==50 and hit_value(2,true)==100)
	simulate(FRAME_SECONDS,4)
	simulate(FRAME_SECONDS,4)
	assert(shots.size()==1)
	simulate(FRAME_SECONDS,0)
	simulate(FRAME_SECONDS,4)
	assert(shots.size()==2)
	for i in 7200:
		if not playing: break
		simulate(FRAME_SECONDS,(4 if i%9==0 else 0)|(1 if i%180<90 else 2))
		if score>0: reached_score = true
	assert(reached_score and best>0)
	flat_view = false
	place_camera()
	assert(camera.position.z>10.0)
	start_run()
	for e in foes: e.node.queue_free()
	foes.clear()
	for i in 50: simulate(FRAME_SECONDS,0)
	assert(wave==2 and foes.size()==40)
	for i in 3: lose_ship()
	assert(not playing and center_title.text=="GAME OVER")
	smoke_arcade_rules()
	print("GALAGA STUDY PASS: formation, scoring, two-shot input, capture/rescue, dual firing and loss, challenge, bonus ships, cameras")
	get_tree().quit()

func smoke_arcade_rules() -> void:
	start_run()
	wave_time = 14.0
	for e in foes: update_foe(e)
	update_capture(0.0)
	assert(beam_id>=0 and captive_id<0)
	wave_time += 1.3
	update_capture(0.0)
	assert(capture_time>0.0 and captive_id>=0)
	update_capture(1.06)
	assert(lives==2 and capture_time==0.0 and prisoner.visible)
	var boss := enemy_by_id(captive_id)
	boss.hp = 1
	var boss_node: Node3D = boss.node
	safe = 2.0
	wave_time = 18.5
	# Search for a natural dive window and put a real projectile on the captor.
	for i in 900:
		wave_time += FRAME_SECONDS
		for e in foes: update_foe(e)
		if boss.dive:
			break
	assert(boss.dive)
	var fired := box(actors,boss_node.position+Vector3(0,0,0.45),Vector3.ONE*0.1,MINT)
	shots.append({"node":fired})
	simulate(FRAME_SECONDS,0)
	assert(captive_id<0 and rescue_time>0)
	for i in 55: update_capture(FRAME_SECONDS)
	assert(dual and wingman.visible and lives==2)
	simulate(FRAME_SECONDS,4)
	assert(shots.size()==2)
	assert(is_equal_approx(shots[1].node.position.x-shots[0].node.position.x,DOUBLE_SPACING))
	lose_ship(x+DOUBLE_SPACING)
	assert(not dual and lives==2)
	start_run()
	add_points(20000)
	assert(lives==4 and next_bonus==70000)
	add_points(50000)
	assert(lives==5 and next_bonus==140000)
	start_run()
	for e in foes: e.node.queue_free()
	foes.clear()
	wave = 2
	advance_wave()
	assert(is_challenge() and wave==3 and foes.size()==40)
	assert(challenge_bonus(0)==0 and challenge_bonus(39)==3900 and challenge_bonus(40)==10000)
	for i in 1440: simulate(FRAME_SECONDS,0)
	assert(lives==3 and score==0 and wave==4 and bolts.is_empty())
	start_run()
	for e in foes: e.node.queue_free()
	foes.clear()
	wave = 2
	advance_wave()
	var bonus_target: Dictionary = foes[0]
	wave_time = 2.02
	update_challenge()
	var target: Vector3 = bonus_target.node.position
	var shot := box(actors,target+Vector3(0,0,0.46),Vector3.ONE*0.10,MINT)
	shots.append({"node":shot})
	simulate(FRAME_SECONDS,0)
	assert(challenge_hits==1 and challenge_total==1 and score==0)
	for i in 1440: simulate(FRAME_SECONDS,0)
	assert(wave==4 and score==100 and lives==3)

	start_run()
	for e in foes: e.node.queue_free()
	foes.clear()
	wave = 2
	advance_wave()
	for e in foes: e.node.queue_free()
	foes.clear()
	assert(challenge_setup(3,0)==Vector3i(0x18,3,0x06))
	assert(challenge_setup(3,1)==Vector3i(0x18,3,0xc6))
	assert(challenge_setup(3,8)==Vector3i(0x08,0,0x07))
	assert(challenge_setup(7,0)==Vector3i(0x10,2,0x08))
	assert(challenge_setup(11,0)==Vector3i(0x68,2,0x0a))
	assert(challenge_setup(35,0)==challenge_setup(3,0))
	assert(convoy_bonus(3)==1000 and convoy_bonus(7)==1000 and convoy_bonus(11)==1500)
	assert(convoy_bonus(19)==2000 and convoy_bonus(27)==3000 and convoy_bonus(39)==3000)
	for group in 5:
		for hit_index in 8:
			record_challenge_hit(group)
		assert(score==(group+1)*1000)
	challenge_intro = 0.0
	simulate(FRAME_SECONDS,0)
	assert(score==15000 and center_title.text=="PERFECT" and challenge_result>0)
	for i in 175: simulate(FRAME_SECONDS,0)
	assert(wave==4 and score==15000 and not center_panel.visible)

func smoke_cabinet() -> void:
	install_arcade_display(false)
	assert(cabinet_phase == CabinetPhase.IDLE)
	var start_event := InputEventKey.new()
	start_event.physical_keycode = KEY_ENTER
	start_event.pressed = true
	assert(not arcade.loaded and not arcade_loader.visible)
	var options_key := InputEventKey.new()
	options_key.physical_keycode = KEY_F2
	options_key.pressed = true
	_input(options_key)
	assert(arcade_loader.visible)
	_unhandled_input(start_event)
	assert(cabinet_phase == CabinetPhase.IDLE)
	_input(options_key)
	assert(not arcade_loader.visible)
	_unhandled_input(start_event)
	assert(cabinet_phase == CabinetPhase.INTRO and not ship.visible)
	for i in INTRO_FRAMES: tick_cabinet(4)
	assert(cabinet_phase == CabinetPhase.PLAY and ship.visible and wave_time == 0.0)
	tick_cabinet(4)
	assert(shots.is_empty())
	tick_cabinet(0)
	tick_cabinet(4)
	assert(shots.size()==1 and shots_fired==1)
	lose_ship()
	assert(cabinet_phase == CabinetPhase.READY and not ship.visible and shots.is_empty())
	assert(ArcadeRenderer.glyph(".") == 0x2a and ArcadeRenderer.glyph("%") == 0x29)
	var paused_time := wave_time
	for i in READY_FRAMES: tick_cabinet(0)
	assert(cabinet_phase == CabinetPhase.PLAY and ship.visible and wave_time==paused_time)
	dual = true
	for i in 3:
		tick_cabinet(0)
		tick_cabinet(4)
	assert(shots.size()==4 and shots_fired==3 and active_volleys()==2)
	shots[0].node.queue_free()
	shots.remove_at(0)
	tick_cabinet(0)
	tick_cabinet(4)
	assert(shots.size()==3 and shots_fired==3 and active_volleys()==2)
	expire_hit_volley(1)
	assert(shots.size()==1 and shots_fired==3 and active_volleys()==1)
	var prior_x := x
	tick_cabinet(2)
	assert(is_equal_approx(x-prior_x,WORLD_PER_PIXEL))
	tick_cabinet(2)
	assert(is_equal_approx(x-prior_x,3.0*WORLD_PER_PIXEL))
	safe = 0.0
	var hit := box(actors,Vector3(x+DOUBLE_SPACING,0,PLAYER_Z),Vector3.ONE*0.1,PINK)
	bolts.append({"node":hit,"velocity":Vector3.ZERO})
	tick_cabinet(0)
	assert(not dual and lives==2 and bolts.is_empty())
	lose_ship()
	lose_ship()
	assert(cabinet_phase==CabinetPhase.GAME_OVER and not playing)
	_unhandled_input(start_event)
	assert(cabinet_phase==CabinetPhase.GAME_OVER)
	hits_landed = 2
	assert(hit_ratio_tenths()==667)
	for i in GAME_OVER_FRAMES: tick_cabinet(0)
	assert(cabinet_phase==CabinetPhase.RESULTS)
	await get_tree().process_frame
	await get_tree().process_frame
	for i in RESULTS_FRAMES: tick_cabinet(0)
	assert(cabinet_phase==CabinetPhase.IDLE)
	var controller_start := InputEventJoypadButton.new()
	controller_start.button_index = JOY_BUTTON_START
	controller_start.pressed = true
	_unhandled_input(controller_start)
	assert(cabinet_phase==CabinetPhase.INTRO and lives==3 and shots_fired==0)
	check_high_scores()
	print("CABINET PASS: built-in start and optional graphics menu, keyboard/controller start, intro, ready, dual shot cap, results, restart and top-five initials")
	get_tree().quit()

func check_high_scores() -> void:
	score = 20000
	begin_initials(0)
	assert(cabinet_phase==CabinetPhase.IDLE and high_scores[4].score==20000)
	score = 32500
	begin_initials(4)
	assert(cabinet_phase==CabinetPhase.INITIALS and score_rank==0 and high_scores[0].name=="   ")
	tick_cabinet(4)
	assert(initial_slot==0)
	tick_cabinet(1)
	assert(initials=="ZAA")
	tick_cabinet(4)
	assert(initial_slot==1 and high_scores[0].name=="Z  ")
	tick_cabinet(2)
	tick_cabinet(4)
	assert(initial_slot==2 and high_scores[0].name=="ZB ")
	tick_cabinet(0)
	tick_cabinet(4)
	assert(cabinet_phase==CabinetPhase.IDLE and high_scores[0].name=="ZBA")
	score = 25000
	begin_initials(0)
	assert(score_rank==1 and high_scores[0].score==32500 and high_scores[4].score==20000)
	tick_cabinet(4)
	tick_cabinet(2)
	phase_frames = 1
	tick_cabinet(0)
	assert(cabinet_phase==CabinetPhase.IDLE and high_scores[1].name=="ABA")
