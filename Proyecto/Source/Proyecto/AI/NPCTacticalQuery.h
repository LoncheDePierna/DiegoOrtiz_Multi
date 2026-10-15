#pragma once

class UObject;
class UEnvQuery;

// Plantilla EQS de distanciamiento, sin afirmar oclusión o cobertura.
UEnvQuery* CreateNPCTacticalQuery(UObject* Outer);
