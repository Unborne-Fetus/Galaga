extends SceneTree
## Optional check with a privately supplied original archive. No game ROM code is run.

func _initialize() -> void:
	call_deferred("run")

func check(ok: bool, detail: String) -> bool:
	if not ok:
		push_error(detail)
		quit(1)
	return ok

func run() -> void:
	if not check(OS.get_cmdline_user_args().size()==1,"Supply a local Galaga arcade ZIP after --."):
		return
	var game = load("res://Main.tscn").instantiate()
	root.add_child(game)
	await process_frame
	# This test is intentionally independent of the saved archive setting.
	if game.arcade.loaded:
		game.arcade.loaded = false
		game.arcade_loader.show()
	var path := OS.get_cmdline_user_args()[0]
	# Exercise the same loader as the dialog, without changing the user's remembered ZIP.
	game.open_arcade_archive(path,false)
	if not check(game.arcade.loaded and not game.arcade_loader.visible,game.arcade_status.text):
		return
	for key in [[0x06,9,true],[0x0e,0,true],[0x16,2,true],[0x1e,3,true],[10,3,false],[0x36,2,false]]:
		var img: Image = game.arcade.texture_for(key[0],key[1],key[2]).get_image()
		var opaque := 0
		for y in img.get_height():
			for x in img.get_width():
				if img.get_pixel(x,y).a>0: opaque += 1
		if not check(opaque>0 and opaque<img.get_width()*img.get_height(),"Invalid decoded texture."):
			return
	var enter := InputEventKey.new()
	enter.physical_keycode = KEY_ENTER
	enter.pressed = true
	Input.parse_input_event(enter)
	await process_frame
	for i in game.INTRO_FRAMES+360:
		game.tick_cabinet(0)
	await process_frame
	if not check(game.playing and game.foes.size()==40 and game.wave==1 and game.ship.visible,"Stage 1 did not start."):
		return
	if not check(game.arcade.get_viewport().size==Vector2i(224,288),"Unexpected arcade viewport."):
		return
	game.score = 32500
	for i in 3: game.lose_ship()
	for i in game.GAME_OVER_FRAMES+game.RESULTS_FRAMES: game.tick_cabinet(0)
	await process_frame
	if not check(game.score_rank==0,"Qualifying score did not reach initials entry."):
		return
	for i in 3:
		game.tick_cabinet(0)
		game.tick_cabinet(4)
	game.idle_frames = game.IDLE_CYCLE_FRAMES/2
	await process_frame
	await process_frame
	if not check(game.high_scores[0].name=="AAA","New initials did not enter the score table."):
		return
	print("REAL ARCADE ARCHIVE PASS: native graphics, keyboard start, Stage 1, and top-five initials")
	quit()
