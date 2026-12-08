uniform sampler2D texture;
uniform float u_time;

void main() {
    vec4 c = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
    if (c.a < 0.05) discard;
    float wave = 0.14 + 0.08 * sin(gl_FragCoord.y * 0.045 + gl_FragCoord.x * 0.008 + u_time * 3.0);
    vec3 dust = vec3(0.82, 0.30, 0.16);
    gl_FragColor = vec4(mix(c.rgb, dust, wave), c.a);
}
