#version 330 core

// Atributos de fragmentos recebidos como entrada ("in") pelo Fragment Shader.
// Neste exemplo, este atributo foi gerado pelo rasterizador como a
// interpolação da posição global e a normal de cada vértice, definidas em
// "shader_vertex.glsl" e "main.cpp".
in vec4 position_world;
in vec4 normal;

// Posição do vértice atual no sistema de coordenadas local do modelo.
in vec4 position_model;

// Coordenadas de textura obtidas do arquivo OBJ (se existirem!)
in vec2 texcoords;

// Matrizes computadas no código C++ e enviadas para a GPU
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

// Identificador que define qual objeto está sendo desenhado no momento
#define SPHERE 0
#define BUNNY  1
#define PLANE  2
#define FLOOR  4
#define TEXTURED 5
#define MATERIAL_COLOR 6
uniform int object_id;
uniform vec3 material_color;
uniform vec3 material_specular;
uniform float material_shininess;
uniform float opacity;
uniform vec3 default_light_direction;
uniform vec3 default_light_color;
#define POINT_LIGHT_COUNT 2
uniform vec3 point_light_positions[POINT_LIGHT_COUNT];
uniform vec3 point_light_color;
uniform float point_light_intensity;
uniform int npc_light_enabled;
uniform vec3 npc_light_position;
uniform vec3 npc_light_color;
uniform float npc_light_intensity;
uniform float fog_cement_start_z;
uniform float fog_yard_boundary_x;
uniform float fog_start_offset;
uniform float fog_end_distance;
uniform float fog_density;
uniform vec3 fog_color;
uniform int security_camera_active;
uniform mat4 directional_shadow_matrix;
uniform float point_shadow_far_plane;
uniform int shadow_receiver;
uniform int shadows_enabled;

// Parâmetros da axis-aligned bounding box (AABB) do modelo
uniform vec4 bbox_min;
uniform vec4 bbox_max;

// Variáveis para acesso das imagens de textura
uniform sampler2D TextureImage0;
uniform sampler2D TextureImage1;
uniform sampler2D TextureImage2;
uniform sampler2D EmissiveTexture;
uniform int has_emissive_texture;
uniform sampler2D directional_shadow_map;
uniform samplerCube point_shadow_map0;
uniform samplerCube point_shadow_map1;

// O valor de saída ("out") de um Fragment Shader é a cor final do fragmento.
out vec4 color;

// Constantes
#define M_PI   3.14159265358979323846
#define M_PI_2 1.57079632679489661923

float DirectionalShadowVisibility(vec3 position, vec3 surfaceNormal)
{
    vec4 lightPosition = directional_shadow_matrix * vec4(position, 1.0);
    vec3 projected = lightPosition.xyz / lightPosition.w;
    projected = projected * 0.5 + 0.5;
    if (projected.z > 1.0 || projected.x < 0.0 || projected.x > 1.0 ||
        projected.y < 0.0 || projected.y > 1.0)
        return 1.0;

    vec3 lightDirection = normalize(default_light_direction);
    float bias = max(0.0005, 0.0015 * (1.0 - dot(surfaceNormal, lightDirection)));
    vec2 texelSize = 1.0 / vec2(textureSize(directional_shadow_map, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth = texture(
                directional_shadow_map,
                projected.xy + vec2(x, y) * texelSize).r;
            shadow += projected.z - bias > closestDepth ? 1.0 : 0.0;
        }
    }
    return 1.0 - shadow / 9.0;
}

float PointShadowVisibility(
    vec3 position,
    vec3 surfaceNormal,
    vec3 lightPosition,
    vec3 lightDirection,
    int lightIndex)
{
    vec3 lightToFragment = position - lightPosition;
    float currentDepth = length(lightToFragment);
    float bias = max(0.025, 0.08 * (1.0 - dot(surfaceNormal, lightDirection)));
    float diskRadius = (1.0 + currentDepth / point_shadow_far_plane) * 0.004;
    const vec3 offsets[8] = vec3[8](
        vec3(1.0, 1.0, 1.0),
        vec3(-1.0, 1.0, 1.0),
        vec3(1.0, -1.0, 1.0),
        vec3(-1.0, -1.0, 1.0),
        vec3(1.0, 1.0, -1.0),
        vec3(-1.0, 1.0, -1.0),
        vec3(1.0, -1.0, -1.0),
        vec3(-1.0, -1.0, -1.0));

    float shadow = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        vec3 sampleDirection = lightToFragment + offsets[i] * diskRadius;
        float closestDepth = lightIndex == 0
            ? texture(point_shadow_map0, sampleDirection).r * point_shadow_far_plane
            : texture(point_shadow_map1, sampleDirection).r * point_shadow_far_plane;
        shadow += currentDepth - bias > closestDepth ? 1.0 : 0.0;
    }
    return 1.0 - shadow / 8.0;
}

void main()
{
    // Obtemos a posição da câmera utilizando a inversa da matriz que define o
    // sistema de coordenadas da câmera.
    vec4 origin = vec4(0.0, 0.0, 0.0, 1.0);
    vec4 camera_position = inverse(view) * origin;

    // O fragmento atual é coberto por um ponto que percente à superfície de um
    // dos objetos virtuais da cena. Este ponto, p, possui uma posição no
    // sistema de coordenadas global (World coordinates). Esta posição é obtida
    // através da interpolação, feita pelo rasterizador, da posição de cada
    // vértice.
    vec4 p = position_world;

    vec3 n = normalize(normal.xyz);
    vec3 v = normalize(camera_position.xyz - p.xyz);

    // Coordenadas de textura U e V
    float U = 0.0;
    float V = 0.0;

	// Coeficiente de refletância difusa
	vec3 Kd0;

    if ( object_id == SPHERE )
    {
        // PREENCHA AQUI as coordenadas de textura da esfera, computadas com
        // projeção esférica EM COORDENADAS DO MODELO. Utilize como referência
        // o slides 134-150 do documento Aula_20_Mapeamento_de_Texturas.pdf.
        // A esfera que define a projeção deve estar centrada na posição
        // "bbox_center" definida abaixo.

        // Você deve utilizar:
        //   função 'length( )' : comprimento Euclidiano de um vetor
        //   função 'atan( , )' : arcotangente. Veja https://en.wikipedia.org/wiki/Atan2.
        //   função 'asin( )'   : seno inverso.
        //   constante M_PI
        //   variável position_model

        vec4 bbox_center = (bbox_min + bbox_max) / 2.0;
        vec4 d = position_model - bbox_center;

        float rho   = length(d);
        float theta = atan(d.x,d.z);
        float phi   = asin(d.y / rho);

        U = (theta + M_PI) / 2.0 / M_PI;
        V = (phi + M_PI_2) / M_PI;

		// Obtemos a refletância difusa a partir da leitura da imagem TextureImage0
		Kd0 = texture(TextureImage0, vec2(U,V)).rgb;
    }
    else if ( object_id == BUNNY )
    {
        // PREENCHA AQUI as coordenadas de textura do coelho, computadas com
        // projeção planar XY em COORDENADAS DO MODELO. Utilize como referência
        // o slides 99-104 do documento Aula_20_Mapeamento_de_Texturas.pdf,
        // e também use as variáveis min*/max* definidas abaixo para normalizar
        // as coordenadas de textura U e V dentro do intervalo [0,1]. Para
        // tanto, veja por exemplo o mapeamento da variável 'p_v' utilizando
        // 'h' no slides 158-160 do documento Aula_20_Mapeamento_de_Texturas.pdf.
        // Veja também a Questão 4 do Questionário 4 no Moodle.

        float minx = bbox_min.x;
        float maxx = bbox_max.x;

        float miny = bbox_min.y;
        float maxy = bbox_max.y;

        float minz = bbox_min.z;
        float maxz = bbox_max.z;

        U = (position_model.x - minx) / (maxx - minx);
        V = (position_model.y - miny) / (maxy - miny);

		// Obtemos a refletância difusa a partir da leitura da imagem TextureImage0
		Kd0 = texture(TextureImage0, vec2(U,V)).rgb;
    }
    else if ( object_id == PLANE )
    {
        // Coordenadas de textura do plano, obtidas do arquivo OBJ.
        U = texcoords.x;
        V = texcoords.y;

		// Obtemos a refletância difusa a partir da leitura da imagem TextureImage1
		Kd0 = texture(TextureImage1, vec2(U,V)).rgb;
    }
    else if ( object_id == FLOOR )
    {
        vec2 floorTexcoords = texcoords * vec2(4.0, 2.0);
        Kd0 = texture(TextureImage2, floorTexcoords).rgb;
    }
    else if ( object_id == TEXTURED )
    {
        Kd0 = texture(TextureImage0, texcoords).rgb;
    }
    else if ( object_id == MATERIAL_COLOR )
    {
        Kd0 = material_color;
    }

    vec3 defaultL = normalize(default_light_direction);
    vec3 defaultHalf = normalize(defaultL + v);
    float defaultDiffuse = max(dot(n, defaultL), 0.0);
    float defaultSpecular = pow(
        max(dot(n, defaultHalf), 0.0),
        max(material_shininess, 1.0));

    const float reflectanceScale = 0.25;
    vec3 diffuseReflectance = Kd0 * reflectanceScale;
    vec3 specularReflectance = material_specular * reflectanceScale;

    vec3 ambient = diffuseReflectance * 0.025;
    vec3 defaultLighting = default_light_color *
        (diffuseReflectance * defaultDiffuse +
         specularReflectance * defaultSpecular);
    vec3 pointLighting = vec3(0.0);
    for (int lightIndex = 0; lightIndex < POINT_LIGHT_COUNT; ++lightIndex)
    {
        vec3 lightOffset = point_light_positions[lightIndex] - p.xyz;
        float lightDistance = length(lightOffset);
        vec3 pointL = lightOffset / max(lightDistance, 0.0001);
        vec3 pointHalf = normalize(pointL + v);
        float pointDiffuse = max(dot(n, pointL), 0.0);
        float pointSpecular = pow(
            max(dot(n, pointHalf), 0.0),
            max(material_shininess, 1.0));
        float attenuation = 1.0 / (
            1.0 + 0.09 * lightDistance +
            0.032 * lightDistance * lightDistance);
        vec3 thisPointLighting = point_light_color * point_light_intensity *
            attenuation * (diffuseReflectance * pointDiffuse +
                           specularReflectance * pointSpecular);
        if (shadow_receiver != 0 && shadows_enabled != 0)
        {
            thisPointLighting *= PointShadowVisibility(
                p.xyz,
                n,
                point_light_positions[lightIndex],
                pointL,
                lightIndex);
        }
        pointLighting += thisPointLighting;
    }
    vec3 npcLighting = vec3(0.0);
    if (npc_light_enabled != 0)
    {
        vec3 lightOffset = npc_light_position - p.xyz;
        float lightDistance = length(lightOffset);
        vec3 npcL = lightOffset / max(lightDistance, 0.0001);
        vec3 npcHalf = normalize(npcL + v);
        float npcDiffuse = max(dot(n, npcL), 0.0);
        float npcSpecular = pow(
            max(dot(n, npcHalf), 0.0),
            max(material_shininess, 1.0));
        float npcAttenuation = 1.0 / (
            1.0 + 0.09 * lightDistance +
            0.032 * lightDistance * lightDistance);
        npcLighting = npc_light_color * npc_light_intensity *
            npcAttenuation *
            (diffuseReflectance * npcDiffuse +
             specularReflectance * npcSpecular);
    }
    vec3 emissive = has_emissive_texture != 0
        ? texture(EmissiveTexture, texcoords).rgb
        : vec3(0.0);

    if (shadow_receiver != 0 && shadows_enabled != 0)
        defaultLighting *= DirectionalShadowVisibility(p.xyz, n);

    color.rgb =
        ambient + defaultLighting + pointLighting + npcLighting + emissive;
    float fogDistance = max(
        fog_cement_start_z - p.z,
        p.x - fog_yard_boundary_x);
    fogDistance -= max(fog_start_offset, 0.0);
    fogDistance = clamp(fogDistance, 0.0, fog_end_distance);
    if (security_camera_active != 0 &&
        object_id != SPHERE &&
        opacity >= 1.0 &&
        has_emissive_texture == 0)
    {
        fogDistance = fog_end_distance;
    }
    float fogAmount = 1.0 - exp(-fog_density * fogDistance);
    color.rgb = mix(color.rgb, fog_color, fogAmount);

    color.a = opacity;

    // Cor final com correção gamma, considerando monitor sRGB.
    // Veja https://en.wikipedia.org/w/index.php?title=Gamma_correction&oldid=751281772#Windows.2C_Mac.2C_sRGB_and_TV.2Fvideo_standard_gammas
    color.rgb = pow(color.rgb, vec3(1.0,1.0,1.0)/2.2);
} 

