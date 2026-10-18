#include "SimTruckConfig.h"

int32 USimTruckConfig::GetPrice(int32 Engine, int32 Gearbox, int32 Tank) const
{
	int32 P = BasePrice;
	if (Engines.IsValidIndex(Engine)) { P += Engines[Engine].Price; }
	if (Gearboxes.IsValidIndex(Gearbox)) { P += Gearboxes[Gearbox].Price; }
	if (Tanks.IsValidIndex(Tank)) { P += Tanks[Tank].Price; }
	return P;
}
