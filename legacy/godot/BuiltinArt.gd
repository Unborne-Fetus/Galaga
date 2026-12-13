extends RefCounted
## Independently drawn pixel art. Contains no arcade ROM data or decoded assets.

const FONT := [
	"0e11131519110e","040c040404040e","0e11010204081f","1e01010601111e","02060a121f0202",
	"1f101e0101110e","0610101e11110e","1f010204080808","0e11110e11110e","0e11110f01020c",
	"0e11111f111111","1e11111e11111e","0f10101010100f","1e11111111111e","1f10101e10101f",
	"1f10101e101010","0e11101711110f","1111111f111111","0e04040404040e","0702020202120c",
	"11121418141211","1010101010101f","111b1515111111","11191915131311","0e11111111110e",
	"1e11111e101010","0e11111115120d","1e11111e141211","0f10100e01011e","1f040404040404",
	"1111111111110e","11111111110a04","11111115151b11","11110a040a1111","11110a04040404",
	"1f01020408101f"
]
const INK := [Color("#30e7fb"),Color("#ff4145"),Color("#4bbcff"),Color("#fcfcf5"),Color("#ef71e3"),Color("#ffe25b")]
const WINGS := [
	["....1....1....",".....1..1.....","...11211211...","..1222112221..",".122331133221.","12332211223321","12221111112221",".121111111121.","..12.11.21....",".....11......."],
	["1............1","111........111",".1211....1121.","..1231111321..","...12211221...","....133331....","....122221....","...11.11.11...","......11......"],
	["....1....1....",".....1..1.....","....122221....","..1132112311..",".122321123221.","12331111113321",".122133331221.","..1122222211..","....11..11....","....1....1...."],
]
const FIGHTER := [
	".......1.......",".......1.......","......121......","......131......",".....11311.....",".....12321.....",
	"..1..11211..1..","..1.1111111.1..",".1121111111211.",".1111111111111.","1111.11111.1111","11....121....11","......1.1......"
]

static func fill(image: Image, rows: Array, palette: Array, ox: int, oy: int) -> void:
	for y in rows.size():
		var row: String = rows[y]
		for x in row.length():
			var pen := row.unicode_at(x)-49
			if pen>=0 and pen<palette.size():
				image.set_pixel(x+ox,y+oy,palette[pen])

static func fighter(captive: bool) -> Image:
	var image := Image.create_empty(16,16,false,Image.FORMAT_RGBA8)
	var white := Color("#ffddd0") if captive else Color("#f9fff9")
	fill(image,FIGHTER,[white,Color("#ff4145"),Color("#4e92e9")],0,1)
	return image

static func character(code: int, palette: int) -> Image:
	var image := Image.create_empty(8,8,false,Image.FORMAT_RGBA8)
	if code in [0x49,0x4a,0x4b,0x4c]:
		var part := code-0x49
		return fighter(false).get_region(Rect2i((part%2)*8,(part/2)*8,8,8))
	var rows := ""
	if code>=0 and code<FONT.size(): rows = FONT[code]
	match code:
		0x26: rows="0000001f000000"
		0x29: rows="19190204081313"
		0x2a: rows="00000000000c0c"
		0x2c: rows="04040404040004"
		0x2e: rows="0e11171017110e"
	var color: Color = INK[palette%INK.size()]
	if not rows.is_empty():
		for y in 7:
			var bits := rows.substr(y*2,2).hex_to_int()
			for x in 5:
				if bits&(16>>x): image.set_pixel(x+1,y,color)
	if code>=0x36 and code<=0x48:
		var width := 3 if code<=0x39 else 5
		for y in 8:
			for x in range(1,1+width):
				if code%2==0 or (y<3 and x!=2):
					image.set_pixel(x,y,Color("#e94741") if x==1 else Color("#ffd94b"))
	return image

static func sprite(code: int, palette: int) -> Image:
	if code==0x06: return fighter(palette==0x0b)
	var image := Image.create_empty(16,16,false,Image.FORMAT_RGBA8)
	if code==0x30:
		image.fill_rect(Rect2i(7,5,2,6),Color("#ff4e72") if palette==0x0b else Color("#d3ffff"))
		return image
	if code>=0x20 and code<0x28:
		var age := code&3
		for i in 12:
			var angle := (i+age*0.13)*TAU/12.0
			var radius := float(age+2)+(2.0 if i%3==0 else 1.0)
			var px := Vector2i(roundi(7.5+cos(angle)*radius),roundi(7.5+sin(angle)*radius))
			image.set_pixelv(px,Color("#ffdc57") if i%2==0 else Color("#fb5540"))
		return image
	var family := code&0x78
	var layout := 0 if family==8 else 1 if family==0x10 else 2
	var base := Color("#55e666") if palette==0 else Color("#52a6ff") if palette==1 else Color("#ff5968") if palette==2 else Color("#5bd6ff")
	if family>=0x50: base = Color.from_hsv(float((family>>3)+palette)*0.071,0.68,0.96)
	fill(image,WINGS[layout],[base,base.darkened(0.36),Color("#ffe45d")],1,2)
	var frame := code&7
	if frame==6: return image
	var rotated := Image.create_empty(16,16,false,Image.FORMAT_RGBA8)
	var turn := -1.57 if frame==0 else 0.0 if frame==7 else -(6-frame)*PI/12
	for y in 16:
		for x in 16:
			var src := Vector2i(((Vector2(x,y)-Vector2(7.5,7.5)).rotated(-turn)+Vector2(7.5,7.5)).round())
			if Rect2i(0,0,16,16).has_point(src): rotated.set_pixel(x,y,image.get_pixelv(src))
	if frame==7:
		for x in [1,14]:
			for y in range(2,13): rotated.set_pixel(x,y,Color.TRANSPARENT)
	return rotated
