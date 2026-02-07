#version 330 core
out vec4 FragColor;

in vec2 TexCoords;
in vec3 Normal;
in vec3 FragPos;

uniform vec4 uColor;
uniform bool uHasTexture;
uniform bool uIsCircle;
uniform sampler2D uDiffMap1;
uniform vec3 uViewPos;
uniform bool uIsPassenger; // NOVO: za posebno osvetljenje putnika

void main() {
    if (uIsCircle) {
        float dist = length(TexCoords - vec2(0.5, 0.5));
        if (dist > 0.5) discard;
    }

    vec4 baseColor = uHasTexture ? texture(uDiffMap1, TexCoords) : uColor;

    // --- OSVETLJENJE ---
    
    // Za putnike: jednostavnije, svetlije osvetljenje
    if (uIsPassenger) {
        vec3 ambient = vec3(0.6, 0.6, 0.65); // Svetliji ambient
        
        // Difuzno svetlo odozgo (plafon)
        vec3 lightPos = vec3(0.0, 1.8, 1.0);
        vec3 lightColor = vec3(0.8, 0.8, 0.75);
        
        vec3 norm = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * lightColor * 0.7;
        
        vec3 result = (ambient + diffuse) * baseColor.rgb;
        FragColor = vec4(result, baseColor.a);
        return;
    }
    
    // Za ostatak scene: kompleksnije osvetljenje
    vec3 lightPos1 = vec3(0.0, 1.5, 0.0);
    vec3 lightColor1 = vec3(1.0, 0.95, 0.85);
    
    vec3 lightPos2 = vec3(-0.5, 0.3, -1.5);
    vec3 lightColor2 = vec3(0.4, 0.6, 0.8);
    
    vec3 sunDir = normalize(vec3(0.5, -1.0, 0.3));
    vec3 sunColor = vec3(1.0, 0.98, 0.9);
    
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(uViewPos - FragPos);
    
    // === SVETLO 1: Plafon ===
    vec3 light1Dir = normalize(lightPos1 - FragPos);
    float distance1 = length(lightPos1 - FragPos);
    float attenuation1 = 1.0 / (1.0 + 0.09 * distance1 + 0.032 * distance1 * distance1);
    
    float diff1 = max(dot(norm, light1Dir), 0.0);
    vec3 diffuse1 = diff1 * lightColor1 * attenuation1;
    
    vec3 reflectDir1 = reflect(-light1Dir, norm);
    float spec1 = pow(max(dot(viewDir, reflectDir1), 0.0), 32.0);
    vec3 specular1 = 0.3 * spec1 * lightColor1 * attenuation1;
    
    // === SVETLO 2: Instrument tabla ===
    vec3 light2Dir = normalize(lightPos2 - FragPos);
    float distance2 = length(lightPos2 - FragPos);
    float attenuation2 = 1.0 / (1.0 + 0.14 * distance2 + 0.07 * distance2 * distance2);
    
    float diff2 = max(dot(norm, light2Dir), 0.0);
    vec3 diffuse2 = diff2 * lightColor2 * attenuation2;
    
    vec3 reflectDir2 = reflect(-light2Dir, norm);
    float spec2 = pow(max(dot(viewDir, reflectDir2), 0.0), 16.0);
    vec3 specular2 = 0.2 * spec2 * lightColor2 * attenuation2;
    
    // === SVETLO 3: Sunce ===
    float diffSun = max(dot(norm, -sunDir), 0.0);
    vec3 diffuseSun = 0.4 * diffSun * sunColor;
    
    vec3 reflectDirSun = reflect(sunDir, norm);
    float specSun = pow(max(dot(viewDir, reflectDirSun), 0.0), 8.0);
    vec3 specularSun = 0.15 * specSun * sunColor;
    
    // === AMBIENT ===
    vec3 ambient = 0.25 * vec3(0.9, 0.95, 1.0);
    
    // === KOMBINOVANJE ===
    vec3 lighting = ambient 
                  + diffuse1 + specular1 
                  + diffuse2 + specular2 
                  + diffuseSun + specularSun;
    
    vec3 result = lighting * baseColor.rgb;
    
    // Magla
    float depth = gl_FragCoord.z / gl_FragCoord.w;
    float fog = clamp(1.0 - (depth * 0.04), 0.75, 1.0);
    
    FragColor = vec4(result * fog, baseColor.a);
}