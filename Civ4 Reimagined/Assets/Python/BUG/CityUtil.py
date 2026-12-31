## CityUtil
##
## Collection of utility functions for dealing with cities.
##
## Copyright (c) 2009 The BUG Mod.
##
## Author: EmperorFool

from CvPythonExtensions import *


## Globals

gc = CyGlobalContext()


## Growth and Starvation

# Civ4 Reimagined
def getHurryType(city, szPayment):
	"""
	Returns how the city can hurry what it produces now, by paying with "GOLD" or "POPULATION".
	There are different types for units and buildings.
	"""
	if city.isProductionUnit():
		return gc.getInfoTypeForString("HURRY_" + szPayment + "_UNITS")
	return gc.getInfoTypeForString("HURRY_" + szPayment + "_BUILDINGS")

def willGrowThisTurn(city):
	"""
	Returns True if <city> will increase its population due to growth this turn.
	
	Emphasize No Growth must be off for the city, and its food rate plus storage must reach the growth threshold.
	"""
	return not city.AI_isEmphasize(5) and city.getFood() + city.foodDifference(True, False) >= city.growthThreshold()

def willShrinkThisTurn(city):
	"""
	Returns True if <city> will decrease its population due to starvation this turn.
	
	It must have at least two population, and its food rate plus storage must be negative.
	"""
	return city.getPopulation() > 1 and city.getFood() + city.foodDifference(True, False) < 0
