# Build-specific, exact provider artifact identities; no runtime environment override.
file(SHA256 "${MATERIAL}" material_sha)
file(SHA256 "${C1}" c1_sha)
file(SHA256 "${LPST}" lpst_sha)
get_filename_component(out_dir "${OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${out_dir}")
file(WRITE "${OUTPUT}" "#pragma once\n#define IE_MATERIAL_SHA256 \"${material_sha}\"\n#define IE_C1_SHA256 \"${c1_sha}\"\n#define IE_LPST_SHA256 \"${lpst_sha}\"\n")
