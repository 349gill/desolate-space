#include <cassert>
#include "EntityManager.h"
#include "LocationComponent.h"

int main() {
    // TODO: Add better tests
    ECSEngine::EntityManager<ECSEngine::LocationComponent> em;

    auto e1 = em.CreateEntity("a");
    auto e2 = em.CreateEntity("b");

    em.AddComponent(e1, ECSEngine::LocationComponent{10.f, 20.f});

    assert(em.HasComponent<ECSEngine::LocationComponent>(e1));
    assert(em.GetComponent<ECSEngine::LocationComponent>(e1).loc.x == 10.f);

    em.RemoveEntity(e1);

    assert(!em.IsValid(e1) && !em.HasComponent<ECSEngine::LocationComponent>(e1));
    assert(em.IsValid(e2));

    return 0;

}
