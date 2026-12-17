#include "BatchedMoleculeRenderer.h"

#include "BallAndStickRender.h"
#include "core/element_radii.h"
#include "Geometry.h"
#include "raymath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace {
#ifdef __EMSCRIPTEN__
constexpr const char* sphereVertexSource = R"glsl(#version 300 es
precision highp float;
precision highp int;
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
out vec2 sphereCoordinate;
out vec3 sphereCenterView;
out float sphereRadius;
out vec4 sphereColor;
void main() {
    vec4 centerView = matView * matModel * vec4(vertexPosition, 1.0);
    vec4 centerClip = matProjection * centerView;
    float radius = vertexNormal.x;
    vec2 corner = vertexTexCoord;
    centerClip.xy += corner * radius * vec2(matProjection[0][0], matProjection[1][1]);
    gl_Position = centerClip;
    sphereCoordinate = corner;
    sphereCenterView = centerView.xyz;
    sphereRadius = radius;
    sphereColor = vertexColor;
}
)glsl";
constexpr const char* sphereFragmentSource = R"glsl(#version 300 es
precision highp float;
precision highp int;
in vec2 sphereCoordinate;
in vec3 sphereCenterView;
in float sphereRadius;
in vec4 sphereColor;
uniform mat4 matProjection;
uniform vec3 lightDirectionView;
out vec4 finalColor;
void main() {
    float radiusSquared = dot(sphereCoordinate, sphereCoordinate);
    if (radiusSquared > 1.0 || sphereCenterView.z >= sphereRadius) discard;
    float normalZ = sqrt(max(0.0, 1.0 - radiusSquared));
    vec3 surfacePosition = sphereCenterView + vec3(sphereCoordinate * sphereRadius, normalZ * sphereRadius);
    vec4 clipPosition = matProjection * vec4(surfacePosition, 1.0);
    gl_FragDepth = (clipPosition.z / clipPosition.w) * 0.5 + 0.5;
    vec3 normal = normalize(vec3(sphereCoordinate, normalZ));
    vec3 light = normalize(-lightDirectionView);
    vec3 view = normalize(-surfacePosition);
    vec3 reflected = reflect(-light, normal);
    float diffuse = max(dot(normal, light), 0.0);
    float specular = 0.5 * pow(max(dot(view, reflected), 0.0), 32.0);
    vec3 rgb = sphereColor.rgb * (0.15 + diffuse) + vec3(specular);
    finalColor = vec4(rgb, sphereColor.a);
}
)glsl";
constexpr const char* cylinderVertexSource = R"glsl(#version 300 es
precision highp float;
precision highp int;
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matView;
out vec3 fragmentPosition;
out vec3 fragmentNormal;
out vec4 fragmentColor;
void main() {
    vec4 worldPosition = matModel * vec4(vertexPosition, 1.0);
    fragmentPosition = worldPosition.xyz;
    fragmentNormal = normalize(mat3(matModel) * vertexNormal);
    fragmentColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)glsl";
constexpr const char* cylinderFragmentSource = R"glsl(#version 300 es
precision highp float;
precision highp int;
in vec3 fragmentPosition;
in vec3 fragmentNormal;
in vec4 fragmentColor;
uniform vec3 viewPos;
uniform vec3 lightDir;
out vec4 finalColor;
void main() {
    vec3 normal = normalize(fragmentNormal);
    vec3 light = normalize(-lightDir);
    vec3 view = normalize(viewPos - fragmentPosition);
    vec3 reflected = reflect(-light, normal);
    float diffuse = max(dot(normal, light), 0.0);
    float specular = 0.5 * pow(max(dot(view, reflected), 0.0), 32.0);
    finalColor = vec4(fragmentColor.rgb * (0.15 + diffuse) + vec3(specular), fragmentColor.a);
}
)glsl";
#else
constexpr const char* sphereVertexSource = R"glsl(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
out vec2 sphereCoordinate;
out vec3 sphereCenterView;
out float sphereRadius;
out vec4 sphereColor;
void main() {
    vec4 centerView = matView * matModel * vec4(vertexPosition, 1.0);
    vec4 centerClip = matProjection * centerView;
    float radius = vertexNormal.x;
    vec2 corner = vertexTexCoord;
    centerClip.xy += corner * radius * vec2(matProjection[0][0], matProjection[1][1]);
    gl_Position = centerClip;
    sphereCoordinate = corner;
    sphereCenterView = centerView.xyz;
    sphereRadius = radius;
    sphereColor = vertexColor;
}
)glsl";
constexpr const char* sphereFragmentSource = R"glsl(#version 330
in vec2 sphereCoordinate;
in vec3 sphereCenterView;
in float sphereRadius;
in vec4 sphereColor;
uniform mat4 matProjection;
uniform vec3 lightDirectionView;
out vec4 finalColor;
void main() {
    float radiusSquared = dot(sphereCoordinate, sphereCoordinate);
    if (radiusSquared > 1.0 || sphereCenterView.z >= sphereRadius) discard;
    float normalZ = sqrt(max(0.0, 1.0 - radiusSquared));
    vec3 surfacePosition = sphereCenterView + vec3(sphereCoordinate * sphereRadius, normalZ * sphereRadius);
    vec4 clipPosition = matProjection * vec4(surfacePosition, 1.0);
    gl_FragDepth = (clipPosition.z / clipPosition.w) * 0.5 + 0.5;
    vec3 normal = normalize(vec3(sphereCoordinate, normalZ));
    vec3 light = normalize(-lightDirectionView);
    vec3 view = normalize(-surfacePosition);
    vec3 reflected = reflect(-light, normal);
    float diffuse = max(dot(normal, light), 0.0);
    float specular = 0.5 * pow(max(dot(view, reflected), 0.0), 32.0);
    vec3 rgb = sphereColor.rgb * (0.15 + diffuse) + vec3(specular);
    finalColor = vec4(rgb, sphereColor.a);
}
)glsl";
constexpr const char* cylinderVertexSource = R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matView;
out vec3 fragmentPosition;
out vec3 fragmentNormal;
out vec4 fragmentColor;
void main() {
    vec4 worldPosition = matModel * vec4(vertexPosition, 1.0);
    fragmentPosition = worldPosition.xyz;
    fragmentNormal = normalize(mat3(matModel) * vertexNormal);
    fragmentColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)glsl";
constexpr const char* cylinderFragmentSource = R"glsl(#version 330
in vec3 fragmentPosition;
in vec3 fragmentNormal;
in vec4 fragmentColor;
uniform vec3 viewPos;
uniform vec3 lightDir;
out vec4 finalColor;
void main() {
    vec3 normal = normalize(fragmentNormal);
    vec3 light = normalize(-lightDir);
    vec3 view = normalize(viewPos - fragmentPosition);
    vec3 reflected = reflect(-light, normal);
    float diffuse = max(dot(normal, light), 0.0);
    float specular = 0.5 * pow(max(dot(view, reflected), 0.0), 32.0);
    finalColor = vec4(fragmentColor.rgb * (0.15 + diffuse) + vec3(specular), fragmentColor.a);
}
)glsl";
#endif

constexpr std::size_t maxSphereInstancesPerMesh = 16000;
constexpr std::size_t maxCylindersPerMesh = 4095;
constexpr int cylinderSides = 8;

bool IsPackedMeshReady(const Mesh& mesh) {
    return mesh.vaoId > 0 && mesh.vboId != nullptr && mesh.vertexCount > 0 && mesh.triangleCount > 0;
}

Mesh UploadPackedMesh(const std::vector<float>& vertices, const std::vector<float>& texcoords,
                      const std::vector<float>& normals, const std::vector<unsigned char>& colors,
                      const std::vector<unsigned short>& indices) {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(vertices.size() / 3);
    mesh.triangleCount = static_cast<int>(indices.size() / 3);
    mesh.vertices = static_cast<float*>(MemAlloc(vertices.size() * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(texcoords.size() * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(normals.size() * sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(colors.size() * sizeof(unsigned char)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(indices.size() * sizeof(unsigned short)));
    if (!mesh.vertices || !mesh.texcoords || !mesh.normals || !mesh.colors || !mesh.indices) {
        UnloadMesh(mesh);
        return {};
    }
    std::memcpy(mesh.vertices, vertices.data(), vertices.size() * sizeof(float));
    std::memcpy(mesh.texcoords, texcoords.data(), texcoords.size() * sizeof(float));
    std::memcpy(mesh.normals, normals.data(), normals.size() * sizeof(float));
    std::memcpy(mesh.colors, colors.data(), colors.size() * sizeof(unsigned char));
    std::memcpy(mesh.indices, indices.data(), indices.size() * sizeof(unsigned short));
    UploadMesh(&mesh, false);
    if (!IsPackedMeshReady(mesh)) {
        UnloadMesh(mesh);
        return {};
    }
    return mesh;
}

void AddColor(std::vector<unsigned char>& colors, Color color) {
    colors.push_back(color.r);
    colors.push_back(color.g);
    colors.push_back(color.b);
    colors.push_back(color.a);
}

Vector3 ViewLightDirection(const Camera3D& camera, Vector3 lightDirection) {
    const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    const Vector3 up = Vector3Normalize(Vector3CrossProduct(right, forward));
    return {Vector3DotProduct(lightDirection, right), Vector3DotProduct(lightDirection, up),
            -Vector3DotProduct(lightDirection, forward)};
}
}

void BatchedMoleculeRenderer::UnloadMeshes() {
    for (Mesh mesh : sphereMeshes) UnloadMesh(mesh);
    for (Mesh mesh : cylinderMeshes) UnloadMesh(mesh);
    sphereMeshes.clear();
    cylinderMeshes.clear();
    ready = false;
}

void BatchedMoleculeRenderer::Invalidate() {
    UnloadMeshes();
}

void BatchedMoleculeRenderer::Unload() {
    UnloadMeshes();
    if (sphereMaterial.maps) {
        MemFree(sphereMaterial.maps);
        sphereMaterial = {};
    }
    if (cylinderMaterial.maps) {
        MemFree(cylinderMaterial.maps);
        cylinderMaterial = {};
    }
    if (IsShaderValid(sphereShader)) UnloadShader(sphereShader);
    if (IsShaderValid(cylinderShader)) UnloadShader(cylinderShader);
    sphereShader = {};
    cylinderShader = {};
}

bool BatchedMoleculeRenderer::Build(std::span<const Atom> atoms, std::span<const Bond> bonds,
                                    const MoleculeSelection& selection,
                                    std::span<const std::size_t> measuredAtoms,
                                    MoleculeStyle style, MoleculeRadii radii) {
    UnloadMeshes();
    if (!IsShaderValid(sphereShader)) sphereShader = LoadShaderFromMemory(sphereVertexSource, sphereFragmentSource);
    if (!IsShaderValid(cylinderShader)) cylinderShader = LoadShaderFromMemory(cylinderVertexSource, cylinderFragmentSource);
    if (!IsShaderValid(sphereShader) || !IsShaderValid(cylinderShader)) return false;

    if (!sphereMaterial.maps) sphereMaterial = LoadMaterialDefault();
    if (!cylinderMaterial.maps) cylinderMaterial = LoadMaterialDefault();
    sphereMaterial.shader = sphereShader;
    cylinderMaterial.shader = cylinderShader;
    sphereMaterial.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    cylinderMaterial.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    sphereLightDirection = GetShaderLocation(sphereShader, "lightDirectionView");
    cylinderViewPosition = GetShaderLocation(cylinderShader, "viewPos");
    cylinderLightDirection = GetShaderLocation(cylinderShader, "lightDir");

    for (std::size_t firstAtom = 0; firstAtom < atoms.size(); firstAtom += maxSphereInstancesPerMesh) {
        const std::size_t endAtom = std::min(atoms.size(), firstAtom + maxSphereInstancesPerMesh);
        std::vector<float> vertices;
        std::vector<float> texcoords;
        std::vector<float> normals;
        std::vector<unsigned char> colors;
        std::vector<unsigned short> indices;
        vertices.reserve((endAtom - firstAtom) * 12);
        texcoords.reserve((endAtom - firstAtom) * 8);
        normals.reserve((endAtom - firstAtom) * 12);
        colors.reserve((endAtom - firstAtom) * 16);
        indices.reserve((endAtom - firstAtom) * 6);
        for (std::size_t i = firstAtom; i < endAtom; ++i) {
            const Atom& atom = atoms[i];
            const float radius = BallAndStickRender::AtomMeshRadius * getAtomicRadius(atom.type) * radii.atomScale;
            const Color color = DisplayAtomColor(style, atom.type,
                selection.IsHighlighted(MoleculeItemKind::Atom, i),
                std::ranges::find(measuredAtoms, i) != measuredAtoms.end());
            const auto base = static_cast<unsigned short>((i - firstAtom) * 4);
            for (const auto corner : std::array<std::array<float, 2>, 4>{{{-1.0f, -1.0f}, {-1.0f, 1.0f},
                                                                           {1.0f, -1.0f}, {1.0f, 1.0f}}}) {
                vertices.insert(vertices.end(), {atom.x, atom.y, atom.z});
                texcoords.insert(texcoords.end(), {corner[0], corner[1]});
                normals.insert(normals.end(), {radius, 0.0f, 0.0f});
                AddColor(colors, color);
            }
            indices.insert(indices.end(), {base, static_cast<unsigned short>(base + 2),
                static_cast<unsigned short>(base + 1), static_cast<unsigned short>(base + 2),
                static_cast<unsigned short>(base + 3), static_cast<unsigned short>(base + 1)});
        }
        Mesh mesh = UploadPackedMesh(vertices, texcoords, normals, colors, indices);
        if (!IsPackedMeshReady(mesh)) { UnloadMeshes(); return false; }
        sphereMeshes.push_back(mesh);
    }

    const auto addCylinder = [&](std::vector<float>& vertices, std::vector<float>& texcoords,
                                 std::vector<float>& normals, std::vector<unsigned char>& colors,
                                 std::vector<unsigned short>& indices, const Bond& bond,
                                 Color color1, Color color2) {
        const Vector3 start = AtomPosition(atoms[bond.atom1]);
        const Vector3 end = AtomPosition(atoms[bond.atom2]);
        const Vector3 axis = Vector3Normalize(Vector3Subtract(end, start));
        if (Vector3LengthSqr(axis) == 0.0f) return;
        Vector3 u = Vector3CrossProduct(axis, {0.0f, 1.0f, 0.0f});
        if (Vector3LengthSqr(u) < 1.0e-6f) u = Vector3CrossProduct(axis, {1.0f, 0.0f, 0.0f});
        u = Vector3Normalize(u);
        const Vector3 v = Vector3Normalize(Vector3CrossProduct(axis, u));
        const float radius = MoleculeRadii::BaseBondRadius * radii.bondScale;
        const auto base = static_cast<unsigned short>(vertices.size() / 3);
        for (int side = 0; side < cylinderSides; ++side) {
            const float angle = 2.0f * PI * side / cylinderSides;
            const Vector3 normal = Vector3Normalize(Vector3Add(Vector3Scale(u, std::cos(angle)),
                                                               Vector3Scale(v, std::sin(angle))));
            const Vector3 radial = Vector3Scale(normal, radius);
            for (int endpoint = 0; endpoint < 2; ++endpoint) {
                const Vector3 position = Vector3Add(endpoint == 0 ? start : end, radial);
                vertices.insert(vertices.end(), {position.x, position.y, position.z});
                texcoords.insert(texcoords.end(), {0.0f, 0.0f});
                normals.insert(normals.end(), {normal.x, normal.y, normal.z});
                AddColor(colors, endpoint == 0 ? color1 : color2);
            }
            const auto current = static_cast<unsigned short>(base + side * 2);
            const auto next = static_cast<unsigned short>(base + ((side + 1) % cylinderSides) * 2);
            indices.insert(indices.end(), {current, next, static_cast<unsigned short>(current + 1),
                next, static_cast<unsigned short>(next + 1), static_cast<unsigned short>(current + 1)});
        }
    };

    for (std::size_t firstBond = 0; firstBond < bonds.size(); firstBond += maxCylindersPerMesh) {
        const std::size_t endBond = std::min(bonds.size(), firstBond + maxCylindersPerMesh);
        std::vector<float> vertices;
        std::vector<float> texcoords;
        std::vector<float> normals;
        std::vector<unsigned char> colors;
        std::vector<unsigned short> indices;
        vertices.reserve((endBond - firstBond) * cylinderSides * 6);
        texcoords.reserve((endBond - firstBond) * cylinderSides * 4);
        normals.reserve((endBond - firstBond) * cylinderSides * 6);
        colors.reserve((endBond - firstBond) * cylinderSides * 8);
        indices.reserve((endBond - firstBond) * cylinderSides * 6);
        for (std::size_t i = firstBond; i < endBond; ++i) {
            const Bond& bond = bonds[i];
            const bool selected = selection.IsHighlighted(MoleculeItemKind::Bond, i);
            const Color color1 = selected ? SelectionColor : BondColor(style, atoms[bond.atom1].type);
            const Color color2 = selected || style == MoleculeStyle::Default
                ? color1 : BondColor(style, atoms[bond.atom2].type);
            addCylinder(vertices, texcoords, normals, colors, indices, bond, color1, color2);
        }
        if (indices.empty()) continue;
        Mesh mesh = UploadPackedMesh(vertices, texcoords, normals, colors, indices);
        if (!IsPackedMeshReady(mesh)) { UnloadMeshes(); return false; }
        cylinderMeshes.push_back(mesh);
    }
    ready = !sphereMeshes.empty();
    return ready;
}

bool BatchedMoleculeRenderer::Draw(std::span<const Atom> atoms, std::span<const Bond> bonds,
                                   const MoleculeSelection& selection,
                                   std::span<const std::size_t> measuredAtoms, MoleculeStyle style,
                                   MoleculeRadii radii, const Camera3D& camera, Vector3 lightDirection) {
    if (!ready && !Build(atoms, bonds, selection, measuredAtoms, style, radii)) return false;

    const Vector3 viewLightDirection = ViewLightDirection(camera, lightDirection);
    SetShaderValue(sphereShader, sphereLightDirection, &viewLightDirection, SHADER_UNIFORM_VEC3);
    SetShaderValue(cylinderShader, cylinderViewPosition, &camera.position, SHADER_UNIFORM_VEC3);
    SetShaderValue(cylinderShader, cylinderLightDirection, &lightDirection, SHADER_UNIFORM_VEC3);
    for (const Mesh& mesh : sphereMeshes) DrawMesh(mesh, sphereMaterial, MatrixIdentity());
    for (const Mesh& mesh : cylinderMeshes) DrawMesh(mesh, cylinderMaterial, MatrixIdentity());
    return true;
}
