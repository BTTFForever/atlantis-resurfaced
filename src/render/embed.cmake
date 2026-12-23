file(READ ${IN} words)
file(WRITE ${OUT} "static const uint32_t ${NAME}[] = {${words}};\n")
