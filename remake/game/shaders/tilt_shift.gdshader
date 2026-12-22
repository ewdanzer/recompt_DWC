// Tilt-shift for the HD-2D look: a quad over the whole screen that keeps a horizontal band sharp and blurs the rest,
// more where the scene is far from the focus distance. It reads the scene's colour (HDR, before glow and tonemapping)
// and depth, so the glow still sees the bright lamps.
shader_type spatial;
render_mode unshaded, fog_disabled, depth_test_disabled, depth_draw_never, cull_disabled;

uniform sampler2D screen_texture : hint_screen_texture, filter_linear_mipmap, repeat_disable;
uniform sampler2D depth_texture : hint_depth_texture, filter_nearest, repeat_disable;

uniform float focus_center : hint_range(0.0, 1.0) = 0.55;  // height of the sharp band, from the top
uniform float focus_band : hint_range(0.0, 1.0) = 0.18;    // height of the sharp band
uniform float max_blur_px = 6.0;                             // blur radius at the edges, in pixels of a 1080p screen
uniform float depth_weight : hint_range(0.0, 1.0) = 0.5;     // 0: by screen height only; 1: by depth only
uniform float focus_distance = 14.0;                         // metres from the camera that stay sharp (the camera's)
uniform float ramp : hint_range(0.01, 1.0) = 0.35;           // screen height over which the blur reaches its maximum

const int TAPS = 16;
const float GOLDEN_ANGLE = 2.39996323;

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
}

void fragment() {
	vec2 uv = SCREEN_UV;
	float by_screen = smoothstep(0.0, ramp, abs(uv.y - focus_center) - focus_band * 0.5);
	float depth = texture(depth_texture, uv).x;
	vec4 view = INV_PROJECTION_MATRIX * vec4(uv * 2.0 - 1.0, depth, 1.0);
	float distance = -view.z / view.w;
	float by_depth = clamp(abs(distance - focus_distance) / focus_distance, 0.0, 1.0);
	float amount = mix(by_screen, by_depth, depth_weight);
	vec2 size = vec2(textureSize(screen_texture, 0));
	float radius = amount * max_blur_px * size.y / 1080.0;
	vec3 color;
	if (radius < 0.5) {
		color = textureLod(screen_texture, uv, 0.0).rgb;
	} else {
		// A Vogel disc of taps, read from a smaller mip when the disc is wide.
		float lod = max(0.0, log2(radius / 4.0));
		vec3 sum = vec3(0.0);
		for (int i = 0; i < TAPS; i++) {
			float r = sqrt((float(i) + 0.5) / float(TAPS)) * radius;
			float a = float(i) * GOLDEN_ANGLE;
			sum += textureLod(screen_texture, uv + vec2(cos(a), sin(a)) * r / size, lod).rgb;
		}
		color = sum / float(TAPS);
	}
	ALBEDO = color;
	ALPHA = 1.0;
}
