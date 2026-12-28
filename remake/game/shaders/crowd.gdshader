shader_type spatial;
render_mode cull_disabled, specular_disabled;
// The arena's spectators (ArenaStands): each instance is one of the sheet's people, whose second row has the arms up.
// INSTANCE_CUSTOM: x which of them, y when it moves.

uniform sampler2D people : source_color, filter_nearest_mipmap;
uniform vec2 sheet = vec2(6.0, 2.0);
uniform float cheer = 0.0;

void vertex() {
	float when = TIME * 8.0 + INSTANCE_CUSTOM.y * TAU;
	float up = cheer > 0.0 && sin(when * 0.5) > -0.6 ? 1.0 : 0.0;
	VERTEX.y += cheer * abs(sin(when)) * 0.12 + sin(when * 0.2) * 0.008;
	UV = (UV + vec2(INSTANCE_CUSTOM.x, up)) / sheet;
}

void fragment() {
	vec4 c = texture(people, UV);
	ALBEDO = c.rgb * 0.8;
	ALPHA = c.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
}
