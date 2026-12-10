-- Aster-authored falling-block example. All gameplay uses the public Lua API.
local asset = 'Assets/BlockFall.gltf'
local shapes = {
    {{-1,0},{0,0},{1,0},{2,0}}, {{-1,1},{-1,0},{0,0},{1,0}},
    {{1,1},{-1,0},{0,0},{1,0}}, {{0,1},{1,1},{0,0},{1,0}},
    {{0,1},{1,1},{-1,0},{0,0}}, {{0,1},{-1,0},{0,0},{1,0}},
    {{-1,1},{0,1},{0,0},{1,0}}
}
local names = {'I','J','L','O','S','T','Z'}
local board, active, ghosts, preview, owned, initialCells = {}, {}, {}, {}, {}, {}
local bag, nextKind, kind, column, row, rotation, randomState, initialSeed
local score, lines, gravity, direction, repeatTime, repeating, paused, over
local controller, status, panel, scoreDigits, lineDigits
local lastScore, lastLines, lastNext, displayState, ghostShown

local function id(number)
    return '0b4d5bb5-54e8-4e7d-9e00-' .. string.format('%012x', number)
end
local function create(name, mesh, scale)
    local entity = Aster.CreateEntity(name)
    owned[entity] = true
    entity:SetMeshRenderer(asset, mesh)
    entity:SetScale(scale or 1, scale or 1, scale or 1)
    return entity
end
local function destroy(entity)
    if entity:IsAlive() then entity:Destroy() end
    owned[entity] = nil
end
local function cellPosition(entity, x, y)
    entity:SetPosition(x - 4.5, y - 9.5, 0)
end
local function offsets(piece, orientation)
    local result = {}
    for _, point in ipairs(shapes[piece]) do
        local x,y = point[1],point[2]
        if piece ~= 4 then
            for turn = 1,orientation do x,y = y,-x end
        end
        result[#result+1] = {x,y}
    end
    return result
end
local function valid(piece, x, y, orientation)
    for _, point in ipairs(offsets(piece, orientation)) do
        local cx,cy = x + point[1],y + point[2]
        if cx < 0 or cx >= 10 or cy < 0 or cy >= 20 or board[cy+1][cx+1] then return false end
    end
    return true
end
local function takePiece()
    if #bag == 0 then
        bag = {1,2,3,4,5,6,7}
        for index = 7,2,-1 do
            randomState = (randomState * 1103515245 + 12345) % 2147483648
            local other = randomState % index + 1
            bag[index],bag[other] = bag[other],bag[index]
        end
    end
    return table.remove(bag)
end
local function counter(entities, value)
    local text = string.format('%0' .. #entities .. 'd', value)
    for index,entity in ipairs(entities) do
        entity:SetMeshRenderer(asset, 10 + tonumber(text:sub(index,index)))
    end
end
local function refreshStatus()
    if score ~= lastScore then counter(scoreDigits, score); lastScore = score end
    if lines ~= lastLines then counter(lineDigits, lines); lastLines = lines end
    controller:SetName(string.format('BlockFall score=%d lines=%d piece=%s x=%d y=%d rotation=%d state=%s',
        score,lines,names[kind] or '-',column or 4,row or 18,rotation or 0,
        over and 'over' or paused and 'paused' or 'playing'))
    local mode = over and 'over' or paused and 'paused' or 'playing'
    if mode ~= displayState then
        displayState = mode
        if over or paused then
            status:SetMeshRenderer(asset,over and 25 or 24)
            status:SetPosition(over and -2.93 or -1.92,0,2)
            panel:SetMeshRenderer(asset,31)
        else status:RemoveMeshRenderer(); panel:RemoveMeshRenderer() end
    end
end
local function renderPiece()
    local ghostRow = row
    if not over then
        while valid(kind,column,ghostRow-1,rotation) do ghostRow = ghostRow-1 end
    end
    local showGhost = not over and ghostRow ~= row
    if showGhost ~= ghostShown then
        for _,entity in ipairs(ghosts) do
            if showGhost then entity:SetMeshRenderer(asset,7) else entity:RemoveMeshRenderer() end
        end
        ghostShown = showGhost
    end
    for index,point in ipairs(offsets(kind,rotation)) do
        if active[index] then cellPosition(active[index],column+point[1],row+point[2]) end
        if showGhost then
            cellPosition(ghosts[index],column+point[1],ghostRow+point[2])
        end
    end
    if lastNext ~= nextKind then
        lastNext = nextKind
        for index,point in ipairs(shapes[nextKind]) do
            preview[index]:SetMeshRenderer(asset,nextKind-1)
            preview[index]:SetPosition(8 + point[1]*0.6,0.4 + point[2]*0.6,0)
        end
    end
    refreshStatus()
end
local function spawn()
    kind,nextKind = nextKind,takePiece()
    column,row,rotation,gravity = 4,18,0,0
    active = {}
    if not valid(kind,column,row,rotation) then over = true
    else
        for index = 1,4 do active[index] = create('BlockFall active '..index,kind-1) end
    end
    renderPiece()
end
local function clearRows()
    local remaining,cleared = {},0
    for y = 0,19 do
        local full = true
        for x = 1,10 do if not board[y+1][x] then full = false end end
        if full then
            for _,entity in pairs(board[y+1]) do destroy(entity) end
            cleared = cleared+1
        else remaining[#remaining+1] = board[y+1] end
    end
    while #remaining < 20 do remaining[#remaining+1] = {} end
    board = remaining
    for y = 0,19 do
        for x,entity in pairs(board[y+1]) do
            cellPosition(entity,x-1,y)
            entity:SetName(string.format('BlockFall cell %d %d',x-1,y))
        end
    end
    if cleared > 0 then
        score = math.min(999999,score + ({100,300,500,800})[cleared]*(1+math.floor(lines/10)))
        lines = math.min(999,lines+cleared)
    end
end
local function lock()
    for index,point in ipairs(offsets(kind,rotation)) do
        board[row+point[2]+1][column+point[1]+1] = active[index]
    end
    clearRows()
    controller:PlayAudio()
    spawn()
end
local function move(dx,dy)
    if not valid(kind,column+dx,row+dy,rotation) then return false end
    column,row = column+dx,row+dy
    return true
end
local function rotate(turn)
    local orientation = (rotation+turn)%4
    for _,kick in ipairs({{0,0},{-1,0},{1,0},{-2,0},{2,0},{0,-1},{0,1},{0,2}}) do
        if valid(kind,column+kick[1],row+kick[2],orientation) then
            column,row,rotation = column+kick[1],row+kick[2],orientation
            return true
        end
    end
end
local function restart()
    for entity in pairs(owned) do if entity:IsAlive() then entity:Destroy() end end
    owned,board,active,ghosts,preview,bag = {},{},{},{},{},{}
    for y = 1,20 do board[y] = {} end
    for _,cell in ipairs(initialCells) do
        local entity = create(string.format('BlockFall cell %d %d',cell[1],cell[2]),cell[3])
        cellPosition(entity,cell[1],cell[2])
        board[cell[2]+1][cell[1]+1] = entity
    end
    for index = 1,4 do
        ghosts[index] = create('BlockFall ghost '..index,7)
        preview[index] = create('BlockFall next '..index,0,0.6)
    end
    randomState,score,lines,paused,over = initialSeed,0,0,false,false
    direction,repeatTime,repeating = 0,0,false
    lastScore,lastLines,lastNext,displayState,ghostShown = nil,nil,nil,nil,true
    nextKind = takePiece()
    controller:StopAudio()
    spawn()
end

return {
    OnCreate = function(self)
        controller = self
        local seedText = self:GetName():match('^BlockFall seed=(.*)$')
        if seedText then assert(seedText:match('^%d+$'), 'Seed must be a decimal integer') end
        initialSeed = seedText and tonumber(seedText) or 1907
        assert(initialSeed >= 1 and initialSeed < 2147483648 and initialSeed == math.floor(initialSeed))
        scoreDigits,lineDigits = {},{}
        for index = 0,5 do scoreDigits[index+1] = assert(Aster.FindEntity(id(0x1100+index))) end
        for index = 0,2 do lineDigits[index+1] = assert(Aster.FindEntity(id(0x1110+index))) end
        status = assert(Aster.FindEntity(id(0x1120)))
        panel = assert(Aster.FindEntity(id(0x1121)))
        local occupied = {}
        local rowCounts = {}
        for _,entity in ipairs(Aster.GetEntities()) do
            local name = entity:GetName()
            if name:match('^BlockFall cell ') then
                local x,y = name:match('^BlockFall cell ([^ ]+) ([^ ]+)$')
                x,y = tonumber(x),tonumber(y)
                assert(x and y and x == math.floor(x) and y == math.floor(y) and x >= 0 and y >= 0 and x < 10 and y < 20)
                local path,mesh = entity:GetMeshRenderer()
                assert(not occupied[y*10+x] and path == asset and mesh >= 0 and mesh < 7)
                occupied[y*10+x] = true
                rowCounts[y] = (rowCounts[y] or 0)+1
                initialCells[#initialCells+1] = {x,y,mesh}
                owned[entity] = true
            end
        end
        for _,count in pairs(rowCounts) do assert(count < 10, 'Starting rows must have an empty cell') end
        restart()
    end,
    OnUpdate = function(self,dt)
        if not Aster.Input.IsFocused() then return end
        if Aster.Input.WasKeyPressed('R') then restart(); return end
        if Aster.Input.WasKeyPressed('P') and not over then paused = not paused; refreshStatus() end
        if paused or over then return end
        local changed = false
        local right = Aster.Input.IsKeyDown('Right') or Aster.Input.IsKeyDown('D')
        local left = Aster.Input.IsKeyDown('Left') or Aster.Input.IsKeyDown('A')
        local nextDirection = right == left and 0 or right and 1 or -1
        local rightPressed = Aster.Input.WasKeyPressed('Right') or Aster.Input.WasKeyPressed('D')
        local leftPressed = Aster.Input.WasKeyPressed('Left') or Aster.Input.WasKeyPressed('A')
        local pressedDirection = rightPressed == leftPressed and 0 or rightPressed and 1 or -1
        if pressedDirection ~= 0 then
            changed = move(pressedDirection,0)
            direction,repeatTime,repeating = nextDirection,0,false
        elseif nextDirection ~= direction then
            direction,repeatTime,repeating = nextDirection,0,false
            if direction ~= 0 then changed = move(direction,0) end
        elseif direction ~= 0 then
            repeatTime = repeatTime+dt
            local interval = repeating and 0.075 or 0.2
            if repeatTime >= interval then
                changed = move(direction,0)
                repeatTime,repeating = repeatTime-interval,true
            end
        end
        if Aster.Input.WasKeyPressed('Up') or Aster.Input.WasKeyPressed('X') then changed = rotate(1) or changed end
        if Aster.Input.WasKeyPressed('Z') then changed = rotate(-1) or changed end
        if Aster.Input.WasKeyPressed('Space') then
            local distance = 0
            while move(0,-1) do distance = distance+1 end
            score = math.min(999999,score+distance*2)
            lock()
            return
        end
        if Aster.Input.WasKeyPressed('Down') or Aster.Input.WasKeyPressed('S') then
            if not move(0,-1) then lock(); return end
            score,gravity,changed = math.min(999999,score+1),0,true
        end
        gravity = gravity+dt
        local soft = Aster.Input.IsKeyDown('Down') or Aster.Input.IsKeyDown('S')
        local interval = soft and 0.05 or math.max(0.08,0.8*0.85^math.floor(lines/10))
        if gravity >= interval then
            gravity = gravity-interval
            if not move(0,-1) then lock(); return end
            changed = true
            if soft then score = math.min(999999,score+1) end
        end
        if changed then renderPiece() end
    end,
    OnDestroy = function(self)
        self:StopAudio()
        for entity in pairs(owned) do if entity:IsAlive() then entity:Destroy() end end
        owned = {}
    end
}
