// Scrolling waveform from the CLX Waveform TOP's Peak Data output.
// Row 0: (min, max) per column, -1..1. Row 1: column colour.
uniform float uPos;   // playhead, 0..1 through the track
uniform float uZoom;  // fraction of the track on screen

out vec4 fragColor;

vec2 peaks(float t)  { return texture(sTD2DInputs[0], vec2(t, 0.25)).xy; }
vec3 colour(float t) { return texture(sTD2DInputs[0], vec2(t, 0.75)).rgb; }

void main()
{
	vec2 uv = vUV.st;
	float t = uPos + (uv.x - 0.5) * uZoom;
	vec3 bg = vec3(0.035, 0.035, 0.045);
	vec3 col = bg;

	if (t >= 0.0 && t <= 1.0) {
		// Smooth height and colour over neighbouring columns.
		float stepT = uTD2DInfos[0].res.x;
		float amp = 0.0;
		vec3 c = vec3(0.0);
		for (int i = -2; i <= 2; i++) {
			float w = 3.0 - abs(float(i));
			float tt = clamp(t + float(i) * stepT, 0.0, 1.0);
			vec2 pk = peaks(tt);
			amp += max(abs(pk.x), abs(pk.y)) * w;
			c += colour(tt) * w;
		}
		amp /= 9.0;
		c /= 9.0;
		// Ease the height so loud masters still show their shape.
		amp = pow(clamp(amp, 0.0, 1.0), 1.8) * 0.92;

		float d = abs(uv.y - 0.5) * 2.0;
		float aa = fwidth(d) * 1.5;
		float body = 1.0 - smoothstep(amp - aa, amp + aa, d);
		vec3 lit = c * (0.55 + 0.8 * (1.0 - d / max(amp, 0.001)));
		float played = t < uPos ? 0.45 : 1.0;
		col = mix(bg, lit * played, body);
	}

	// Playhead
	float ph = 1.0 - smoothstep(0.0, fwidth(uv.x) * 1.5, abs(uv.x - 0.5));
	col = mix(col, vec3(1.0), ph * 0.9);

	fragColor = TDOutputSwizzle(vec4(col, 1.0));
}
