/*
 * MapRendererContext.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "MapRendererContextState.h"

#include "IMapRendererContext.h"
#include "mapHandler.h"

#include "../CPlayerInterface.h"
#include "../GameInstance.h"
#include "../adventureMap/AdventureMapInterface.h"

#include "../../lib/callback/CCallback.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapping/CMap.h"

static std::vector<int> buildBlitOrderRank(const CMap * map)
{
	if(!map)
		return {};

	auto order = map->getObjectsInGlobalBlitOrder();
	size_t maxId = 0;
	for(const auto id : order)
		maxId = std::max(maxId, static_cast<size_t>(id.getNum()));

	std::vector<int> rank(maxId + 1, -1);
	for(size_t i = 0; i < order.size(); ++i)
		rank[order[i].getNum()] = static_cast<int>(i);

	return rank;
}

static int getBlitRank(const std::vector<int> & rank, ObjectInstanceID id)
{
	const int idx = id.getNum();
	if(idx >= 0 && static_cast<size_t>(idx) < rank.size() && rank[idx] >= 0)
		return rank[idx];
	return idx;
}

MapRendererContextState::MapRendererContextState()
{
	auto * map = GAME->map().getMap();
	blitOrderRank = buildBlitOrderRank(map);
	auto mapSize = GAME->interface()->cb->getMapSize();

	objects.resize(boost::extents[mapSize.z][mapSize.x][mapSize.y]);

	logGlobal->debug("Loading map objects");
	for(const auto & obj : map->getObjects())
		addObject(obj);
	logGlobal->debug("Done loading map objects");
}

void MapRendererContextState::addObject(const CGObjectInstance * obj)
{
	if(!obj)
		return;

	for(int fx = 0; fx < obj->getWidth(); ++fx)
	{
		for(int fy = 0; fy < obj->getHeight(); ++fy)
		{
			int3 currTile(obj->anchorPos().x - fx, obj->anchorPos().y - fy, obj->anchorPos().z);

			if(GAME->interface()->cb->isInTheMap(currTile) && obj->coveringAt(currTile))
			{
				auto & container = objects[currTile.z][currTile.x][currTile.y];
				auto lessByRank = [this](ObjectInstanceID left, ObjectInstanceID right)
				{
					const int leftRank = getBlitRank(blitOrderRank, left);
					const int rightRank = getBlitRank(blitOrderRank, right);
					if(leftRank != rightRank)
						return leftRank < rightRank;
					return left < right;
				};
				auto position = std::upper_bound(container.begin(), container.end(), obj->id, lessByRank);
				container.insert(position, obj->id);
			}
		}
	}
}

void MapRendererContextState::addMovingObject(const CGObjectInstance * object, const int3 & tileFrom, const int3 & tileDest)
{
	int xFrom = std::min(tileFrom.x, tileDest.x) - object->getWidth();
	int xDest = std::max(tileFrom.x, tileDest.x);
	int yFrom = std::min(tileFrom.y, tileDest.y) - object->getHeight();
	int yDest = std::max(tileFrom.y, tileDest.y);

	for(int x = xFrom; x <= xDest; ++x)
	{
		for(int y = yFrom; y <= yDest; ++y)
		{
			int3 currTile(x, y, object->anchorPos().z);

			if(GAME->interface()->cb->isInTheMap(currTile))
			{
				auto & container = objects[currTile.z][currTile.x][currTile.y];
				auto lessByRank = [this](ObjectInstanceID left, ObjectInstanceID right)
				{
					const int leftRank = getBlitRank(blitOrderRank, left);
					const int rightRank = getBlitRank(blitOrderRank, right);
					if(leftRank != rightRank)
						return leftRank < rightRank;
					return left < right;
				};
				auto position = std::upper_bound(container.begin(), container.end(), object->id, lessByRank);
				container.insert(position, object->id);
			}
		}
	}
}

void MapRendererContextState::removeObject(const CGObjectInstance * object)
{
	for(int z = 0; z < GAME->interface()->cb->getMapSize().z; z++)
		for(int x = 0; x < GAME->interface()->cb->getMapSize().x; x++)
			for(int y = 0; y < GAME->interface()->cb->getMapSize().y; y++)
				vstd::erase(objects[z][x][y], object->id);
}
