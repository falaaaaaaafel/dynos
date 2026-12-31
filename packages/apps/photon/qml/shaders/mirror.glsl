//!HOOK MAIN
//!BIND HOOKED
//!DESC left and right changed

vec4 hook() { return HOOKED_tex(vec2(1.0 - HOOKED_pos.x, HOOKED_pos.y)); }
