# Graphics pipeline

The application is a practical OpenGL 3.3 demonstration. Its scene is rendered by the GPU using vertex arrays, vertex and fragment shaders, depth buffers, textures, framebuffers, and draw calls. The implementation is mainly in `src/app/renderer.*`, `cubie.*`, `camera.*`, `framing.*`, and `shader.h`.

| Stage | Implementation |
| --- | --- |
| Geometry and transforms | Each visible piece has indexed vertex data. Model matrices place and animate pieces; the camera supplies the view matrix. `glm::perspective` supplies the projection matrix. |
| Rasterization and depth | OpenGL rasterizes triangles. Depth testing resolves which sticker or piece is visible. The camera near plane adapts to wide choreographies to preserve depth precision. |
| Surface appearance | A 2D texture provides sticker detail; per-vertex colors supply the cube colors and a white fallback if the image is unavailable. Fragment shaders apply the surface shading. |
| Lighting | Two configurable point lights, material response, attenuation, and a procedural sky are evaluated by shaders. The cube uses a Phong-style lighting model. |
| Shadows | Depth cube maps render the cube from each light; the scene pass samples those maps with optional soft filtering. Shadows are visible on the floor. |
| Antialiasing and post-processing | The scene uses configurable multisample antialiasing. An HDR framebuffer supports bloom; the final pass applies tone mapping and gamma correction. |
| Animation and interaction | A fixed-step update interpolates piece transforms. Mouse picking maps a sticker drag to a layer turn; background dragging orbits the camera. |

```mermaid
flowchart LR
  M[Discrete cube state] --> A[Animated piece transforms]
  A --> S[Shadow depth maps]
  A --> R[Scene rendering]
  S --> R
  C[Perspective camera] --> R
  R --> H[HDR and multisample framebuffer]
  H --> B[Bloom and tone mapping]
  B --> U[HUD and display]
```

The scene is re-framed when an animation extends beyond the normal cube bounds. The framing logic uses the full choreography bounds and the available area beside the HUD, so the cube remains visible at different window sizes. Manual pan and zoom release automatic framing. The frame loop sleeps when idle to avoid drawing unchanged frames continuously.

These features demonstrate real-time raster graphics fundamentals. They are not a physically based path tracer: shadows use maps, lighting is an approximation, and the procedural sky is generated in shaders. Renderer timing and methodology are documented in [performance](PERFORMANCE.md).
