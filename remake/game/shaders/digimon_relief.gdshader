shader_type spatial;
render_mode cull_disabled;
// A Digimon whose pack brings relief or glow (DigimonSprite.show_art): what its sprite draws by itself, a billboard
// round the vertical axis with sharp pixels, cut by the alpha and tinted by `modulate`, plus the two maps, which are laid
// out as the sheet.

uniform sampler2D sheet : source_color, filter_nearest, repeat_disable;
uniform sampler2D relief : hint_normal, filter_nearest, repeat_disable;
uniform sampler2D glow : source_color, hint_default_black, filter_nearest, repeat_disable;

void vertex() {
	if (!OUTPUT_IS_SRGB) {
		COLOR.rgb = mix(pow((COLOR.rgb + vec3(0.055)) * (1.0 / 1.055), vec3(2.4)), COLOR.rgb * (1.0 / 12.92),
				lessThan(COLOR.rgb, vec3(0.04045)));
	}
	vec3 up = vec3(0.0, 1.0, 0.0);
	vec3 size = vec3(length(MODEL_MATRIX[0].xyz), length(MODEL_MATRIX[1].xyz), length(MODEL_MATRIX[2].xyz));
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(normalize(cross(up, MAIN_CAM_INV_VIEW_MATRIX[2].xyz)) * size.x, 0.0),
			vec4(up * size.y, 0.0),
			vec4(normalize(cross(MAIN_CAM_INV_VIEW_MATRIX[0].xyz, up)) * size.z, 0.0), MODEL_MATRIX[3]);
	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);
}

void fragment() {
	vec4 texel = texture(sheet, UV);
	ALBEDO = texel.rgb * COLOR.rgb;
	ALPHA = texel.a * COLOR.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	vec4 own = texture(glow, UV);
	EMISSION = own.rgb * own.a * COLOR.rgb;
	vec3 leaning = texture(relief, UV).rgb;
	if (dFdx(UV.x) < 0.0) {  // flip_h turns the picture, so its right is the left
		leaning.r = 1.0 - leaning.r;
	}
	NORMAL_MAP = leaning;
}
