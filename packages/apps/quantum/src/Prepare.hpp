// Makes the types of Quantum known to an engine; the program and its pictures begin the same way.
#pragma once
#include "Host.hpp"

class QQmlEngine;
void prepare(QQmlEngine& engine, const Asked& asked);
