import { createOpenAPI } from "fumadocs-openapi/server";

/*
 * The plugin API reference: one page per kind (natives, forwards, stocks)
 * under /docs/api, made by fumadocs-openapi from an OpenAPI file.
 *
 * The file, public/openapi/aot-plugin-api.json, is written from the include
 * files (aot.inc, aot_popfiles.inc) by scripts/plugin-api.ts, which the dev,
 * build and typecheck scripts run first. It is also served as it is, at
 * /docs/openapi/aot-plugin-api.json, for tools that read OpenAPI.
 */
const PLUGIN_API_SPEC = "./public/openapi/aot-plugin-api.json";

export const openapi = createOpenAPI({ input: [PLUGIN_API_SPEC] });
