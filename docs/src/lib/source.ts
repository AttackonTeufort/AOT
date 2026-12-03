import { loader } from "fumadocs-core/source";
import { defineDocs } from "fumadocs-mdx/macro";

const docs = defineDocs({ dir: "content/docs" });

/** Every docs page, at /docs/<slug> (the /docs part is next.config's basePath). */
export const source = loader(docs.toFumadocsSource(), { baseUrl: "/" });
