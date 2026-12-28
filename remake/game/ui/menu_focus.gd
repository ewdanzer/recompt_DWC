class_name MenuFocus
## The focus of the menus with a list (docs/desenho-remake-cursor.md).


## Scrolls the list of `row` until it is in view. A list built in this frame has no layout yet, so follow_focus cannot
## find the row: this waits for it. Nothing happens when the row left, or the focus moved on, meanwhile.
static func show_row(row: Control) -> void:
	var tree := row.get_tree()
	for i in 2:  # the containers, then the panel at its new size
		await tree.process_frame
	if not is_instance_valid(row) or not row.is_visible_in_tree() or not row.has_focus():
		return
	var parent := row.get_parent()
	while parent != null and not parent is ScrollContainer:
		parent = parent.get_parent()
	if parent != null:
		(parent as ScrollContainer).ensure_control_visible(row)


## While one of `panels` is open over `under`, nothing in `under` takes the focus: a direction with nowhere to go in the
## panel stays there, instead of reaching a button nobody sees.
static func cover(under: Control, panels: Array[Control]) -> void:
	var tell := func() -> void:
		under.focus_behavior_recursive = Control.FOCUS_BEHAVIOR_DISABLED \
				if panels.any(func(p: Control) -> bool: return p.visible) else Control.FOCUS_BEHAVIOR_INHERITED
	for panel in panels:
		panel.visibility_changed.connect(tell)
	tell.call()
