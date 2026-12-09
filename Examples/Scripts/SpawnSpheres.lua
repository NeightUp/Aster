return {
    OnCreate = function(self)
        for index = 0, 2 do
            local entities = Aster.SpawnPrefab("Prefabs/Sphere.aster.json", (index - 1) * 2.3, index * 2, 0)
            entities[1]:SetName("Spawned sphere " .. tostring(index + 1))
        end
    end
}
