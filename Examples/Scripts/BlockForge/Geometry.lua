-- Pure integer geometry; metadata follows its cell through normalization/rotation.
local Geometry = {}
function Geometry.Normalize(cells)
    if #cells == 0 then return {},0,0 end
    local minX,minY,maxX,maxY = math.huge,math.huge,-math.huge,-math.huge
    for _,p in ipairs(cells) do
        minX,minY,maxX,maxY = math.min(minX,p[1]),math.min(minY,p[2]),math.max(maxX,p[1]),math.max(maxY,p[2])
    end
    local result = {}
    for _,p in ipairs(cells) do result[#result+1] = {p[1]-minX,p[2]-minY,material=p.material or 'standard',core=p.core,color=p.color} end
    table.sort(result,function(a,b) return a[2] == b[2] and a[1] < b[1] or a[2] < b[2] end)
    return result,maxX-minX+1,maxY-minY+1
end
function Geometry.Key(cells)
    local parts = {}
    for _,p in ipairs(Geometry.Normalize(cells)) do parts[#parts+1] = p[1]..','..p[2] end
    return table.concat(parts,';')
end
function Geometry.Rotate(cells,turn)
    local result = {}
    for _,p in ipairs(cells) do result[#result+1] = {turn == 1 and p[2] or -p[2],turn == 1 and -p[1] or p[1],material=p.material,core=p.core,color=p.color} end
    return Geometry.Normalize(result)
end
function Geometry.Validate(cells,c)
    if #cells < c.MinSize or #cells > c.MaxSize then return false,'CHECK PIECE SIZE' end
    local occupied = {}
    for _,p in ipairs(cells) do
        local x,y = p[1],p[2]
        if type(x) ~= 'number' or type(y) ~= 'number' or x ~= math.floor(x) or y ~= math.floor(y)
            or x < 0 or y < 0 or x >= c.Grid or y >= c.Grid then return false,'OUTSIDE GRID' end
        local key = x..','..y
        if occupied[key] then return false,'DUPLICATE CELL' end
        occupied[key] = true
    end
    local normalized,w,h = Geometry.Normalize(cells)
    if w > c.MaxWidth or h > c.MaxHeight or w > c.Width or h > c.Height then return false,'SHAPE TOO WIDE OR TALL' end
    local seen,queue = {[cells[1][1]..','..cells[1][2]]=true},{cells[1]}
    local index = 1
    while queue[index] do
        local p = queue[index]
        for _,d in ipairs({{1,0},{-1,0},{0,1},{0,-1}}) do
            local x,y = p[1]+d[1],p[2]+d[2]
            local key = x..','..y
            if occupied[key] and not seen[key] then seen[key]=true; queue[#queue+1]={x,y} end
        end
        index=index+1
    end
    if #queue ~= #cells then return false,'CELLS MUST CONNECT' end
    return true,'VALID SHAPE',normalized
end
