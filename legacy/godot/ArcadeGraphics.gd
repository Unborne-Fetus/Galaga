extends Node2D

const BuiltinArt = preload("res://BuiltinArt.gd")
## Native 224 x 288 sprite renderer. No ROMs or decoded art are bundled.

const Cabinet = preload("res://ArcadeCabinetPhase.gd")

const FILES := {
	"gg1_9.4l": [4096,"62f1279a784ab2f8218c4137c7accda00e6a3490"],
	"gg1_11.4d": [4096,"e697c180178cabd1d32483c5d8889a40633f7857"],
	"gg1_10.4f": [4096,"c340ed8c25e0979629a9a1730edc762bd72d0cff"],
	"prom-5.5n": [32,"1a6dea13b4af155d9cb5b999a75d4f1eb9c71346"],
	"prom-4.2n": [256,"0281de86c236c88739297ff712e0a4f5c8bf8ab9"],
	"prom-3.1c": [256,"cdd4bc1013f5c11984fdc4fd10e2d2e27120c1e5"],
}
const VISIBLE := Vector2i(224,288)
const FORMATIONS := [0x08,0x10,0x18]
const RGB_RESISTORS := [1000.0,470.0,220.0]
const STAR_PERIOD := 65535
var game: Node3D
var loaded := false
var chars := PackedByteArray()
var sprites := PackedByteArray()
var sprite_lut := PackedByteArray()
var char_lut := PackedByteArray()
var colors := PackedColorArray()
var cache: Dictionary = {}
var stars: Array[Vector3i] = []

func _ready() -> void:
	texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	build_star_hits()

static func digest(bytes: PackedByteArray) -> String:
	var ctx := HashingContext.new()
	ctx.start(HashingContext.HASH_SHA1)
	ctx.update(bytes)
	return ctx.finish().hex_encode()

static func chin(sum: int, shift: int, resistors: Array, pulldown: float = 0.0) -> int:
	var weight := 1.0/pulldown if pulldown>0.0 else 0.0
	var active := 0.0
	for i in resistors.size():
		var value := 1.0 / float(resistors[i])
		weight += value
		if sum & (1 << (shift+i)): active += value
	return roundi(255.0*active/weight)

static func decode_color(v: int) -> Color:
	return Color8(chin(v,0,RGB_RESISTORS),chin(v,3,RGB_RESISTORS),chin(v,6,[470.0,220.0]))

static func read_bit(bytes: PackedByteArray, address: int) -> int:
	return (bytes[address>>3] >> (7 - (address&7))) & 1

static func pixel_pen(bytes: PackedByteArray, code: int, x: int, y: int, sprite: bool) -> int:
	# Board layout is 288 x 224; cabinet rotates 90 degrees clockwise.
	var n := 16 if sprite else 8
	var bx := y
	var by := n-1-x
	var byte_offset := (bx>>2)*8+(by&7)+((by>>3)*32) if sprite else (1-(bx>>2))*8+by
	var address := (code*(64 if sprite else 16)+byte_offset)*8+(bx&3)
	return (read_bit(bytes,address)<<1)|read_bit(bytes,address+4)

func load_archive(path: String) -> String:
	var disk := FileAccess.open(path,FileAccess.READ)
	if disk==null: return "Could not read the ZIP file."
	if disk.get_length()<4 or disk.get_32()!=0x04034b50:
		return "This is not a ZIP archive. Check that the download opens before selecting it."
	disk.close()
	var archive := ZIPReader.new()
	if archive.open(path)!=OK: return "ZIP archive is incomplete or unreadable."
	var where: Dictionary = {}
	var console_rom := false
	for member in archive.get_files():
		var name := member.get_file().to_lower()
		if name.get_extension() in ["nes","sms","a26","a78","gg","sfc","gen","md"]:
			console_rom = true
		if FILES.has(name):
			if where.has(name): return "Duplicate graphics file: "+name
			where[name] = member
	if where.is_empty() and console_rom:
		return "This ZIP contains a console ROM. Select the Namco arcade set instead."
	for name in FILES:
		if not where.has(name): return "Missing original graphics chip: "+name
	var chips: Dictionary = {}
	for name in FILES:
		var data: PackedByteArray = archive.read_file(where[name])
		if data.size()!=FILES[name][0] or digest(data)!=FILES[name][1]:
			return "Chip does not match the original arcade dump: "+name
		chips[name] = data
	archive.close()
	chars = chips["gg1_9.4l"]
	sprites = chips["gg1_11.4d"] + chips["gg1_10.4f"]
	char_lut = chips["prom-4.2n"]
	sprite_lut = chips["prom-3.1c"]
	colors.clear()
	for v in chips["prom-5.5n"]: colors.append(decode_color(v))
	cache.clear()
	loaded = true
	queue_redraw()
	return ""

func use_builtin() -> void:
	loaded = false
	cache.clear()
	queue_redraw()

func texture_for(code: int, palette: int, sprite: bool) -> Texture2D:
	var key := (1<<16 if sprite else 0)|(code<<6)|palette
	if not cache.has(key):
		var image := decode_tile(code,palette,sprite) if loaded else (BuiltinArt.sprite(code,palette) if sprite else BuiltinArt.character(code,palette))
		cache[key] = ImageTexture.create_from_image(image)
	return cache[key]

func decode_tile(code: int, palette: int, sprite: bool) -> Image:
	var n := 16 if sprite else 8
	var image := Image.create_empty(n,n,false,Image.FORMAT_RGBA8)
	var bytes := sprites if sprite else chars
	var lut := sprite_lut if sprite else char_lut
	for yy in n:
		for xx in n:
			var lookup: int = lut[palette*4+pixel_pen(bytes,code,xx,yy,sprite)] & 15
			image.set_pixel(xx,yy,Color(0,0,0,0) if lookup==15 else colors[lookup+(0 if sprite else 16)])
	return image

func build_star_hits() -> void:
	var state := 0x7fff
	for i in STAR_PERIOD:
		if (state&0xfa14)==0x7800:
			var palette_index := ~( ((state>>5)&7) | ((state<<3)&24) | ((state<<2)&32) ) & 63
			var set_id := ((state>>9)&2)|((state>>8)&1)
			stars.append(Vector3i(i,palette_index,set_id))
		var bit := (state ^ (state>>3) ^ (state>>5) ^ (state>>10))&1
		state = (state>>1)|(bit<<15)

static func star_color(index: int) -> Color:
	# Red and green have the unused 1k-ohm lane pulled low. Blue does not.
	var taps := [470.0,220.0]
	return Color8(chin(index,0,taps,1000.0),chin(index,2,taps,1000.0),chin(index,4,taps))

func draw_stars(frame: int) -> void:
	# Fixed set/speed for now. The original changes these using video latches.
	var pre := 22*256
	var phase := posmod(pre+frame,STAR_PERIOD)
	for hit in stars:
		var sample := posmod(hit.x-phase, STAR_PERIOD)
		if sample>=224*256 or not (hit.z in [0,2]): continue
		var raw_x := sample%256+16
		var raw_y := sample>>8
		var rgb := star_color(hit.y)
		draw_rect(Rect2(223-raw_y,raw_x,1,1),rgb)

func tile(code: int, pal: int, at: Vector2) -> void:
	draw_texture(texture_for(code,pal,false),at)

static func glyph(character: String) -> int:
	var n := character.unicode_at(0)
	if n>=48 and n<=57: return n-48
	if n>=65 and n<=90: return n-55
	# Cabinet font glyphs, not ASCII positions.
	match character:
		".": return 0x2a
		"-": return 0x26
		"%": return 0x29
		"!": return 0x2c
		_: return 0x24

func letters(line: String,pal: int,at: Vector2) -> void:
	for i in line.length():
		tile(glyph(line[i]),pal,at+Vector2(i*8,0))

func center_line(line: String,pal: int,y: int) -> void:
	letters(line,pal,Vector2(112-line.length()*4,y))

func actor(code: int,pal: int,p: Vector3, flip_x := false, flip_y := false) -> void:
	var loc := screen_point(p)-Vector2(8,8)
	draw_tex_flipped(code,pal,loc,flip_x,flip_y)

func draw_tex_flipped(code: int,pal: int,loc: Vector2,flip_x: bool,flip_y: bool) -> void:
	var image := texture_for(code,pal,true)
	if not flip_x and not flip_y:
		draw_texture(image,loc)
		return
	draw_set_transform(loc+Vector2(16 if flip_x else 0,16 if flip_y else 0),0,Vector2(-1 if flip_x else 1,-1 if flip_y else 1))
	draw_texture(image,Vector2.ZERO)
	draw_set_transform(Vector2.ZERO)

static func screen_point(p: Vector3) -> Vector2:
	# Y is presentation-only; positions in the gameplay simulation remain unchanged.
	return Vector2(roundf(112.0+p.x*(16.0/1.46)),roundf(154.51+p.z*12.7))

static func stage_tokens(stage: int) -> Array[int]:
	# Each entry is the top tile of one eight-pixel column. Ten, twenty,
	# thirty and fifty use two columns; forty uses the thirty and ten tiles.
	var tokens: Array[int] = []
	for i in stage/50: tokens.append_array([0x46,0x48])
	var remainder := stage%50
	var tens := remainder/10
	if tens==4:
		tokens.append_array([0x42,0x44,0x3a,0x3c])
	elif tens>0:
		tokens.append_array([0x36+4*tens,0x38+4*tens])
	var ones := remainder%10
	if ones>=5:
		tokens.append(0x38)
		ones -= 5
	for i in ones: tokens.append(0x36)
	return tokens

func draw_high_scores(entering: bool, frame: int) -> void:
	if entering:
		letters("ENTER YOUR INITIALS !",4,Vector2(32,48))
		letters("SCORE       NAME",3,Vector2(48,72))
		letters(str(game.score).lpad(6),3,Vector2(40,88))
		for i in 3:
			var pal := 5 if i==game.initial_slot and ((frame>>4)&1)==0 else 3
			letters(game.initials[i],pal,Vector2(152+8*i,88))
		letters("TOP 5",4,Vector2(88,144))
	else:
		letters("THE GALACTIC HEROES",2,Vector2(32,56))
		letters("-- BEST 5 --",4,Vector2(56,112))
	letters("SCORE     NAME",3,Vector2(72,160))
	var ranks := ["1ST","2ND","3RD","4TH","5TH"]
	for i in 5:
		var entry: Dictionary = game.high_scores[i]
		var y := 176+16*i
		var pal := 5 if entering and i==game.score_rank else 3
		letters(ranks[i],pal,Vector2(24,y))
		letters(str(entry.score).lpad(6),pal,Vector2(64,y))
		letters(entry.name,pal,Vector2(160,y))

func _process(_dt: float) -> void:
	queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(0,0,224,288),Color.BLACK)
	if not is_instance_valid(game): return
	var frame: int = game.cabinet_frames
	draw_stars(frame)
	letters("1UP",1,Vector2(24,0))
	letters("HIGH SCORE",1,Vector2(72,0))
	letters(str(game.score).pad_zeros(2).lpad(7),3,Vector2(0,8))
	letters(str(game.best).pad_zeros(2).lpad(7),3,Vector2(80,8))
	if game.cabinet_phase==Cabinet.Phase.INITIALS:
		draw_high_scores(true,frame)
		return
	if game.cabinet_phase==Cabinet.Phase.IDLE:
		if game.idle_frames%game.IDLE_CYCLE_FRAMES >= game.IDLE_CYCLE_FRAMES/2:
			draw_high_scores(false,frame)
			return
		letters("GALAGA",0,Vector2(88,32))
		letters("PUSH START BUTTON",0,Vector2(48,104))
		letters("1ST BONUS FOR   20000 PTS",5,Vector2(32,136))
		letters("2ND BONUS FOR   70000 PTS",5,Vector2(32,160))
		letters("AND FOR EVERY   70000 PTS",5,Vector2(32,184))
		if loaded:
			tile(0x2e,3,Vector2(48,232))
			letters("1981 NAMCO LTD.",3,Vector2(64,232))
		return
	for i in mini(6,maxi(0,game.lives-1)):
		var at := Vector2(i*16,272)
		tile(0x49,3,at)
		tile(0x4a,3,at+Vector2(8,0))
		tile(0x4b,3,at+Vector2(0,8))
		tile(0x4c,3,at+Vector2(8,8))
	var tokens := stage_tokens(game.wave)
	for i in tokens.size():
		var code: int = tokens[i]
		var col := 8*(28-tokens.size()+i)
		var pal := 1 if ((code+2)&0x0c)==8 else 2
		tile(code,pal,Vector2(col,272))
		tile(code+1,pal,Vector2(col,280))
	match game.cabinet_phase:
		Cabinet.Phase.INTRO:
			if game.phase_frames > game.INTRO_FRAMES/2:
				letters("PLAYER 1",0,Vector2(88,144))
			else:
				letters("STAGE 1",0,Vector2(80,144))
			return
		Cabinet.Phase.GAME_OVER:
			letters("GAME OVER",0,Vector2(80,144))
			return
		Cabinet.Phase.RESULTS:
			letters("-RESULTS-",4,Vector2(72,136))
			letters("SHOTS FIRED",5,Vector2(32,160))
			letters("NUMBER OF HITS",5,Vector2(32,184))
			letters("HIT-MISS RATIO",3,Vector2(32,208))
			var ratio: int = game.hit_ratio_tenths()
			letters(str(game.shots_fired),5,Vector2(160,160))
			letters(str(game.hits_landed),5,Vector2(160,184))
			letters("%d.%d" % [ratio/10,ratio%10],3,Vector2(160,208))
			letters("%",3,Vector2(200,208))
			return
		Cabinet.Phase.READY:
			letters("READY",0,Vector2(80,144))
	if game.challenge_result>=0:
		center_line("CHALLENGING STAGE",1,112)
		center_line("NUMBER OF HITS",3,136)
		center_line(str(game.challenge_hits),3,152)
		center_line("PERFECT BONUS" if game.challenge_hits==40 else "BONUS",1,168)
		center_line(str(game.challenge_bonus(game.challenge_hits)),3,184)
		return
	if game.challenge_intro>0.0: center_line("CHALLENGING STAGE",3,136)
	if game.ship.visible: actor(0x06,0x09,game.ship.position)
	if game.wingman.visible: actor(0x06,0x09,game.wingman.position)
	if game.prisoner.visible: actor(0x06,0x0b,game.prisoner.position)
	if game.beam.visible: draw_beam(game.beam.position,game.beam.scale.y,frame)
	for e in game.foes:
		if not e.node.visible: continue
		var kind: int = e.kind
		var palette := (1 if e.hp==1 else 0) if kind==0 else kind+1
		var art_code: int = FORMATIONS[kind]
		if game.is_challenge():
			art_code = e.art_code
			palette = 1 if kind==0 and e.hp==1 else int(e.art_palette)
		var spread := 6+((frame>>4)&1)
		var flip_x := false
		var flip_y := false
		if (e.has("facing") and not e.get("settled",false)) or e.dive:
			var direction: Vector2 = e.get("facing",Vector2.DOWN)
			var radians := atan2(absf(direction.y),absf(direction.x))
			spread = clampi(roundi(radians/(PI/12.0)),0,6)
			flip_x = direction.x<0
			flip_y = direction.y>0
		actor(art_code+spread,palette,e.node.position,flip_x,flip_y)
	for shot in game.shots: actor(0x30,0x09,shot.node.position)
	for shot in game.bolts: actor(0x30,0x0b,shot.node.position,false,true)
	for fx in game.arcade_bursts:
		var index := clampi(int((0.27-float(fx.time))*20.0),0,3)
		actor((0x20 if fx.big else 0x24)+index,0x0b,fx.position)

func draw_beam(p: Vector3,length: float,frame: int) -> void:
	var c := screen_point(p)
	var h := clampi(roundi(length*12.7),0,88)
	for y in range(0,h,3):
		var t := float(y+1)/float(maxi(1,h))
		var dx := roundi(t*15)
		var phase := (y/3+frame/3)%3
		var color: Color = colors[[10,9,13][phase]] if loaded else [Color("#64e6ff"),Color("#9c61fd"),Color("#315fbb")][phase]
		draw_rect(Rect2(c.x-dx,c.y+y-h/2,dx*2+1,1),color)
