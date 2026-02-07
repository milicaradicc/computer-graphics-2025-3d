#version 330 core
out vec4 FragColor;

in vec3 chNormal;  
in vec3 chFragPos;  
in vec2 chUV;
  
uniform vec3 uLightPos; 
uniform vec3 uViewPos; 
uniform vec3 uLightColor;
uniform vec4 uColor;
uniform bool uHasTexture;
uniform sampler2D uDiffMap1;

void main()
{   
    vec3 ambient = 0.2 * uLightColor;
    
    vec3 norm = normalize(chNormal);
    vec3 lightDir = normalize(uLightPos - chFragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * uLightColor;
    
    vec3 viewDir = normalize(uViewPos - chFragPos);
    vec3 reflectDir = reflect(-lightDir, norm);  
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = 0.5 * spec * uLightColor;  

    vec4 objectColor = uHasTexture ? texture(uDiffMap1, chUV) : uColor;
    
    // Ako je objekat providan (staklo), uColor.a će biti manji od 1.0
    FragColor = vec4(ambient + diffuse + specular, 1.0) * objectColor;
}