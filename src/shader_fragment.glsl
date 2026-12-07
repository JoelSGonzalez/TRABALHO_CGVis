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
uniform vec3 point_light_position;
uniform vec3 point_light_color;
uniform float point_light_intensity;
uniform samplerCube point_shadow_map;
uniform float point_light_far_plane;
uniform float fog_cement_start_z;
uniform float fog_yard_boundary_x;
uniform float fog_start_offset;
uniform float fog_end_distance;
uniform float fog_density;
uniform vec3 fog_color;

// Parâmetros da axis-aligned bounding box (AABB) do modelo
uniform vec4 bbox_min;
uniform vec4 bbox_max;

// Variáveis para acesso das imagens de textura
uniform sampler2D TextureImage0;
uniform sampler2D TextureImage1;
uniform sampler2D TextureImage2;

// O valor de saída ("out") de um Fragment Shader é a cor final do fragmento.
out vec4 color;

// Constantes
#define M_PI   3.14159265358979323846
#define M_PI_2 1.57079632679489661923

float PointLightShadow(vec3 fragmentPosition, vec3 surfaceNormal)
{
    vec3 fragmentToLight = fragmentPosition - point_light_position;
    float currentDepth = length(fragmentToLight);
    if (currentDepth >= point_light_far_plane)
        return 0.0;

    vec3 lightDirection = normalize(-fragmentToLight);
    float bias = max(0.005 * (1.0 - dot(surfaceNormal, lightDirection)), 0.001);
    const vec3 sampleOffsets[20] = vec3[](
        vec3( 1.0,  1.0,  1.0), vec3( 1.0, -1.0,  1.0),
        vec3(-1.0, -1.0,  1.0), vec3(-1.0,  1.0,  1.0),
        vec3( 1.0,  1.0, -1.0), vec3( 1.0, -1.0, -1.0),
        vec3(-1.0, -1.0, -1.0), vec3(-1.0,  1.0, -1.0),
        vec3( 1.0,  1.0,  0.0), vec3( 1.0, -1.0,  0.0),
        vec3(-1.0, -1.0,  0.0), vec3(-1.0,  1.0,  0.0),
        vec3( 1.0,  0.0,  1.0), vec3(-1.0,  0.0,  1.0),
        vec3( 1.0,  0.0, -1.0), vec3(-1.0,  0.0, -1.0),
        vec3( 0.0,  1.0,  1.0), vec3( 0.0, -1.0,  1.0),
        vec3( 0.0, -1.0, -1.0), vec3( 0.0,  1.0, -1.0));

    float shadow = 0.0;
    float diskRadius = (1.0 + currentDepth / point_light_far_plane) / 25.0;
    for (int i = 0; i < 20; ++i)
    {
        float closestDepth =
            texture(point_shadow_map, fragmentToLight + sampleOffsets[i] * diskRadius).r *
            point_light_far_plane;
        shadow += currentDepth - bias > closestDepth ? 1.0 : 0.0;
    }
    return shadow / 20.0;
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
        U = texcoords.x * 3.0;
        V = texcoords.y * 2.0;
        Kd0 = texture(TextureImage2, vec2(U,V)).rgb;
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

    vec3 pointOffset = point_light_position - p.xyz;
    float pointDistance = length(pointOffset);
    vec3 pointL = pointOffset / max(pointDistance, 0.0001);
    vec3 pointHalf = normalize(pointL + v);
    float pointDiffuse = max(dot(n, pointL), 0.0);
    float pointSpecular = pow(
        max(dot(n, pointHalf), 0.0),
        max(material_shininess, 1.0));
    float attenuation = 1.0 / (
        1.0 + 0.09 * pointDistance + 0.032 * pointDistance * pointDistance);

    vec3 ambient = Kd0 * 0.025;
    vec3 defaultLighting = default_light_color *
        (Kd0 * defaultDiffuse + material_specular * defaultSpecular);
    float pointVisibility = 1.0 - PointLightShadow(p.xyz, n);
    vec3 pointLighting = point_light_color * point_light_intensity * attenuation *
        pointVisibility *
        (Kd0 * pointDiffuse + material_specular * pointSpecular);

    color.rgb = ambient + defaultLighting + pointLighting;
    float fogDistance = max(
        fog_cement_start_z - p.z,
        p.x - fog_yard_boundary_x);
    fogDistance -= max(fog_start_offset, 0.0);
    fogDistance = clamp(fogDistance, 0.0, fog_end_distance);
    float fogAmount = 1.0 - exp(-fog_density * fogDistance);
    color.rgb = mix(color.rgb, fog_color, fogAmount);

    color.a = opacity;

    // Cor final com correção gamma, considerando monitor sRGB.
    // Veja https://en.wikipedia.org/w/index.php?title=Gamma_correction&oldid=751281772#Windows.2C_Mac.2C_sRGB_and_TV.2Fvideo_standard_gammas
    color.rgb = pow(color.rgb, vec3(1.0,1.0,1.0)/2.2);
} 

