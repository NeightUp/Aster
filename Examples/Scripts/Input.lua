return {
    OnUpdate = function(self, dt)
        local x, y, z = self:GetPosition()
        if Aster.Input.WasKeyPressed("Right") then x = x + 1 end
        if Aster.Input.WasKeyPressed("Left") then x = x - 1 end
        if Aster.Input.WasKeyPressed("Up") then z = z - 1 end
        if Aster.Input.WasKeyPressed("Down") then z = z + 1 end
        if Aster.Input.WasKeyPressed("Space") then y = y + 1 end
        if Aster.Input.WasMousePressed("Left") then x, y, z = 0, 1, 0 end
        local sx, sy = Aster.Input.GetScroll()
        self:SetPosition(x, y + sy * 0.25, z)
    end
}
