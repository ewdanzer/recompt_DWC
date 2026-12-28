shader_type spatial;
render_mode cull_disabled, specular_disabled;
// A flag held at its left edge, in the wind.

uniform vec3 color : source_color = vec3(1.0);

void vertex() {
	float wave = sin(TIME * 4.0 - UV.x * 5.0 + NODE_POSITION_WORLD.x) * UV.x;
	VERTEX.z += wave * 0.12;
	VERTEX.y += wave * 0.03 - UV.x * UV.x * 0.05;
}

void fragment() {
	ALBEDO = color * (UV.y > 0.42 && UV.y < 0.58 ? 1.5 : 1.0);
}
