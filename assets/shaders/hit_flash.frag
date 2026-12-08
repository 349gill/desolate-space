uniform sampler2D texture;
uniform float u_time;

void main() {
    vec4 c = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
    if (c.a < 0.05) discard;
    float pulse = 0.65 + 0.35 * sin(u_time * 36.0);
    gl_FragColor = vec4(mix(c.rgb, vec3(1.0, 0.92, 0.85), pulse), c.a);
}
