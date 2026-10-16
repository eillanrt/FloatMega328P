--------------------------------------------------------------------------------
--                RightShifterSticky53_by_max_55_Freq600_uid4
-- VHDL generated for DummyFPGA @ 600MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca (2008-2011), Florent de Dinechin (2008-2019)
--------------------------------------------------------------------------------
-- Pipeline depth: 4 cycles
-- Clock period (ns): 1.66667
-- Target frequency (MHz): 600
-- Input signals: X S
-- Output signals: R Sticky
--  approx. input signal timings: X: (c1, 0.953333ns)S: (c2, 0.066667ns)
--  approx. output signal timings: R: (c3, 0.250000ns)Sticky: (c4, 1.143333ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity RightShifterSticky53_by_max_55_Freq600_uid4 is
    port (clk : in std_logic;
          X : in  std_logic_vector(52 downto 0);
          S : in  std_logic_vector(5 downto 0);
          R : out  std_logic_vector(54 downto 0);
          Sticky : out  std_logic   );
end entity;

architecture arch of RightShifterSticky53_by_max_55_Freq600_uid4 is
signal ps, ps_d1, ps_d2 :  std_logic_vector(5 downto 0);
   -- timing of ps: (c2, 0.066667ns)
signal Xpadded :  std_logic_vector(54 downto 0);
   -- timing of Xpadded: (c1, 0.953333ns)
signal level6, level6_d1 :  std_logic_vector(54 downto 0);
   -- timing of level6: (c1, 0.953333ns)
signal stk5 :  std_logic;
   -- timing of stk5: (c2, 0.686667ns)
signal level5 :  std_logic_vector(54 downto 0);
   -- timing of level5: (c2, 0.066667ns)
signal stk4, stk4_d1 :  std_logic;
   -- timing of stk4: (c2, 1.276667ns)
signal level4, level4_d1 :  std_logic_vector(54 downto 0);
   -- timing of level4: (c2, 0.616667ns)
signal stk3 :  std_logic;
   -- timing of stk3: (c3, 0.380000ns)
signal level3, level3_d1 :  std_logic_vector(54 downto 0);
   -- timing of level3: (c2, 0.616667ns)
signal stk2, stk2_d1 :  std_logic;
   -- timing of stk2: (c3, 0.940000ns)
signal level2, level2_d1, level2_d2 :  std_logic_vector(54 downto 0);
   -- timing of level2: (c2, 1.166667ns)
signal stk1 :  std_logic;
   -- timing of stk1: (c4, 0.033333ns)
signal level1, level1_d1, level1_d2 :  std_logic_vector(54 downto 0);
   -- timing of level1: (c2, 1.166667ns)
signal stk0 :  std_logic;
   -- timing of stk0: (c4, 0.593333ns)
signal level0 :  std_logic_vector(54 downto 0);
   -- timing of level0: (c3, 0.250000ns)
signal stk :  std_logic;
   -- timing of stk: (c4, 1.143333ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            ps_d1 <=  ps;
            ps_d2 <=  ps_d1;
            level6_d1 <=  level6;
            stk4_d1 <=  stk4;
            level4_d1 <=  level4;
            level3_d1 <=  level3;
            stk2_d1 <=  stk2;
            level2_d1 <=  level2;
            level2_d2 <=  level2_d1;
            level1_d1 <=  level1;
            level1_d2 <=  level1_d1;
         end if;
      end process;
   ps<= S;
   Xpadded <= X&(1 downto 0 => '0');
   level6<= Xpadded;
   stk5 <= '1' when (level6_d1(31 downto 0)/="00000000000000000000000000000000" and ps(5)='1')   else '0';
   level5 <=  level6_d1 when  ps(5)='0'    else (31 downto 0 => '0') & level6_d1(54 downto 32);
   stk4 <= '1' when (level5(15 downto 0)/="0000000000000000" and ps(4)='1') or stk5 ='1'   else '0';
   level4 <=  level5 when  ps(4)='0'    else (15 downto 0 => '0') & level5(54 downto 16);
   stk3 <= '1' when (level4_d1(7 downto 0)/="00000000" and ps_d1(3)='1') or stk4_d1 ='1'   else '0';
   level3 <=  level4 when  ps(3)='0'    else (7 downto 0 => '0') & level4(54 downto 8);
   stk2 <= '1' when (level3_d1(3 downto 0)/="0000" and ps_d1(2)='1') or stk3 ='1'   else '0';
   level2 <=  level3 when  ps(2)='0'    else (3 downto 0 => '0') & level3(54 downto 4);
   stk1 <= '1' when (level2_d2(1 downto 0)/="00" and ps_d2(1)='1') or stk2_d1 ='1'   else '0';
   level1 <=  level2 when  ps(1)='0'    else (1 downto 0 => '0') & level2(54 downto 2);
   stk0 <= '1' when (level1_d2(0 downto 0)/="0" and ps_d2(0)='1') or stk1 ='1'   else '0';
   level0 <=  level1_d1 when  ps_d1(0)='0'    else (0 downto 0 => '0') & level1_d1(54 downto 1);
   stk <= stk0;
   R <= level0;
   Sticky <= stk;
end architecture;

--------------------------------------------------------------------------------
--                          IntAdder_56_Freq600_uid6
-- VHDL generated for DummyFPGA @ 600MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca, Florent de Dinechin (2008-2016)
--------------------------------------------------------------------------------
-- Pipeline depth: 6 cycles
-- Clock period (ns): 1.66667
-- Target frequency (MHz): 600
-- Input signals: X Y Cin
-- Output signals: R
--  approx. input signal timings: X: (c1, 0.403333ns)Y: (c3, 0.800000ns)Cin: (c5, 0.226667ns)
--  approx. output signal timings: R: (c6, 1.320000ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity IntAdder_56_Freq600_uid6 is
    port (clk : in std_logic;
          X : in  std_logic_vector(55 downto 0);
          Y : in  std_logic_vector(55 downto 0);
          Cin : in  std_logic;
          R : out  std_logic_vector(55 downto 0)   );
end entity;

architecture arch of IntAdder_56_Freq600_uid6 is
signal Cin_0, Cin_0_d1 :  std_logic;
   -- timing of Cin_0: (c5, 0.226667ns)
signal X_0, X_0_d1, X_0_d2, X_0_d3, X_0_d4, X_0_d5 :  std_logic_vector(25 downto 0);
   -- timing of X_0: (c1, 0.403333ns)
signal Y_0, Y_0_d1, Y_0_d2, Y_0_d3 :  std_logic_vector(25 downto 0);
   -- timing of Y_0: (c3, 0.800000ns)
signal S_0 :  std_logic_vector(25 downto 0);
   -- timing of S_0: (c6, 0.010000ns)
signal R_0 :  std_logic_vector(24 downto 0);
   -- timing of R_0: (c6, 0.010000ns)
signal Cin_1 :  std_logic;
   -- timing of Cin_1: (c6, 0.010000ns)
signal X_1, X_1_d1, X_1_d2, X_1_d3, X_1_d4, X_1_d5 :  std_logic_vector(31 downto 0);
   -- timing of X_1: (c1, 0.403333ns)
signal Y_1, Y_1_d1, Y_1_d2, Y_1_d3 :  std_logic_vector(31 downto 0);
   -- timing of Y_1: (c3, 0.800000ns)
signal S_1 :  std_logic_vector(31 downto 0);
   -- timing of S_1: (c6, 1.320000ns)
signal R_1 :  std_logic_vector(30 downto 0);
   -- timing of R_1: (c6, 1.320000ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            Cin_0_d1 <=  Cin_0;
            X_0_d1 <=  X_0;
            X_0_d2 <=  X_0_d1;
            X_0_d3 <=  X_0_d2;
            X_0_d4 <=  X_0_d3;
            X_0_d5 <=  X_0_d4;
            Y_0_d1 <=  Y_0;
            Y_0_d2 <=  Y_0_d1;
            Y_0_d3 <=  Y_0_d2;
            X_1_d1 <=  X_1;
            X_1_d2 <=  X_1_d1;
            X_1_d3 <=  X_1_d2;
            X_1_d4 <=  X_1_d3;
            X_1_d5 <=  X_1_d4;
            Y_1_d1 <=  Y_1;
            Y_1_d2 <=  Y_1_d1;
            Y_1_d3 <=  Y_1_d2;
         end if;
      end process;
   Cin_0 <= Cin;
   X_0 <= '0' & X(24 downto 0);
   Y_0 <= '0' & Y(24 downto 0);
   S_0 <= X_0_d5 + Y_0_d3 + Cin_0_d1;
   R_0 <= S_0(24 downto 0);
   Cin_1 <= S_0(25);
   X_1 <= '0' & X(55 downto 25);
   Y_1 <= '0' & Y(55 downto 25);
   S_1 <= X_1_d5 + Y_1_d3 + Cin_1;
   R_1 <= S_1(30 downto 0);
   R <= R_1 & R_0 ;
end architecture;

--------------------------------------------------------------------------------
--                     Normalizer_Z_57_57_57_Freq600_uid8
-- VHDL generated for DummyFPGA @ 600MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Florent de Dinechin, (2007-2020)
--------------------------------------------------------------------------------
-- Pipeline depth: 11 cycles
-- Clock period (ns): 1.66667
-- Target frequency (MHz): 600
-- Input signals: X
-- Output signals: Count R
--  approx. input signal timings: X: (c6, 1.320000ns)
--  approx. output signal timings: Count: (c11, 0.196667ns)R: (c11, 0.746667ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity Normalizer_Z_57_57_57_Freq600_uid8 is
    port (clk : in std_logic;
          X : in  std_logic_vector(56 downto 0);
          Count : out  std_logic_vector(5 downto 0);
          R : out  std_logic_vector(56 downto 0)   );
end entity;

architecture arch of Normalizer_Z_57_57_57_Freq600_uid8 is
signal level6, level6_d1 :  std_logic_vector(56 downto 0);
   -- timing of level6: (c6, 1.320000ns)
signal count5, count5_d1, count5_d2, count5_d3, count5_d4 :  std_logic;
   -- timing of count5: (c7, 0.473333ns)
signal level5, level5_d1 :  std_logic_vector(56 downto 0);
   -- timing of level5: (c7, 1.023333ns)
signal count4, count4_d1, count4_d2, count4_d3 :  std_logic;
   -- timing of count4: (c8, 0.146667ns)
signal level4, level4_d1 :  std_logic_vector(56 downto 0);
   -- timing of level4: (c8, 0.696667ns)
signal count3, count3_d1, count3_d2, count3_d3 :  std_logic;
   -- timing of count3: (c8, 1.266667ns)
signal level3 :  std_logic_vector(56 downto 0);
   -- timing of level3: (c9, 0.350000ns)
signal count2, count2_d1, count2_d2 :  std_logic;
   -- timing of count2: (c9, 0.910000ns)
signal level2, level2_d1 :  std_logic_vector(56 downto 0);
   -- timing of level2: (c9, 1.460000ns)
signal count1, count1_d1 :  std_logic;
   -- timing of count1: (c10, 0.553333ns)
signal level1, level1_d1 :  std_logic_vector(56 downto 0);
   -- timing of level1: (c10, 1.103333ns)
signal count0 :  std_logic;
   -- timing of count0: (c11, 0.196667ns)
signal level0 :  std_logic_vector(56 downto 0);
   -- timing of level0: (c11, 0.746667ns)
signal sCount :  std_logic_vector(5 downto 0);
   -- timing of sCount: (c11, 0.196667ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            level6_d1 <=  level6;
            count5_d1 <=  count5;
            count5_d2 <=  count5_d1;
            count5_d3 <=  count5_d2;
            count5_d4 <=  count5_d3;
            level5_d1 <=  level5;
            count4_d1 <=  count4;
            count4_d2 <=  count4_d1;
            count4_d3 <=  count4_d2;
            level4_d1 <=  level4;
            count3_d1 <=  count3;
            count3_d2 <=  count3_d1;
            count3_d3 <=  count3_d2;
            count2_d1 <=  count2;
            count2_d2 <=  count2_d1;
            level2_d1 <=  level2;
            count1_d1 <=  count1;
            level1_d1 <=  level1;
         end if;
      end process;
   level6 <= X ;
   count5<= '1' when level6_d1(56 downto 25) = (56 downto 25=>'0') else '0';
   level5<= level6_d1(56 downto 0) when count5='0' else level6_d1(24 downto 0) & (31 downto 0 => '0');

   count4<= '1' when level5_d1(56 downto 41) = (56 downto 41=>'0') else '0';
   level4<= level5_d1(56 downto 0) when count4='0' else level5_d1(40 downto 0) & (15 downto 0 => '0');

   count3<= '1' when level4(56 downto 49) = (56 downto 49=>'0') else '0';
   level3<= level4_d1(56 downto 0) when count3_d1='0' else level4_d1(48 downto 0) & (7 downto 0 => '0');

   count2<= '1' when level3(56 downto 53) = (56 downto 53=>'0') else '0';
   level2<= level3(56 downto 0) when count2='0' else level3(52 downto 0) & (3 downto 0 => '0');

   count1<= '1' when level2_d1(56 downto 55) = (56 downto 55=>'0') else '0';
   level1<= level2_d1(56 downto 0) when count1='0' else level2_d1(54 downto 0) & (1 downto 0 => '0');

   count0<= '1' when level1_d1(56 downto 56) = (56 downto 56=>'0') else '0';
   level0<= level1_d1(56 downto 0) when count0='0' else level1_d1(55 downto 0) & (0 downto 0 => '0');

   R <= level0;
   sCount <= count5_d4 & count4_d3 & count3_d3 & count2_d2 & count1_d1 & count0;
   Count <= sCount;
end architecture;

--------------------------------------------------------------------------------
--                         IntAdder_66_Freq600_uid11
-- VHDL generated for DummyFPGA @ 600MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Bogdan Pasca, Florent de Dinechin (2008-2016)
--------------------------------------------------------------------------------
-- Pipeline depth: 13 cycles
-- Clock period (ns): 1.66667
-- Target frequency (MHz): 600
-- Input signals: X Y Cin
-- Output signals: R
--  approx. input signal timings: X: (c11, 1.316667ns)Y: (c0, 0.000000ns)Cin: (c11, 1.296667ns)
--  approx. output signal timings: R: (c13, 1.043333ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity IntAdder_66_Freq600_uid11 is
    port (clk : in std_logic;
          X : in  std_logic_vector(65 downto 0);
          Y : in  std_logic_vector(65 downto 0);
          Cin : in  std_logic;
          R : out  std_logic_vector(65 downto 0)   );
end entity;

architecture arch of IntAdder_66_Freq600_uid11 is
signal Cin_1, Cin_1_d1 :  std_logic;
   -- timing of Cin_1: (c11, 1.296667ns)
signal X_1, X_1_d1 :  std_logic_vector(47 downto 0);
   -- timing of X_1: (c11, 1.316667ns)
signal Y_1, Y_1_d1, Y_1_d2, Y_1_d3, Y_1_d4, Y_1_d5, Y_1_d6, Y_1_d7, Y_1_d8, Y_1_d9, Y_1_d10, Y_1_d11, Y_1_d12 :  std_logic_vector(47 downto 0);
   -- timing of Y_1: (c0, 0.000000ns)
signal S_1 :  std_logic_vector(47 downto 0);
   -- timing of S_1: (c12, 1.320000ns)
signal R_1, R_1_d1 :  std_logic_vector(46 downto 0);
   -- timing of R_1: (c12, 1.320000ns)
signal Cin_2, Cin_2_d1 :  std_logic;
   -- timing of Cin_2: (c12, 1.320000ns)
signal X_2, X_2_d1, X_2_d2 :  std_logic_vector(19 downto 0);
   -- timing of X_2: (c11, 1.316667ns)
signal Y_2, Y_2_d1, Y_2_d2, Y_2_d3, Y_2_d4, Y_2_d5, Y_2_d6, Y_2_d7, Y_2_d8, Y_2_d9, Y_2_d10, Y_2_d11, Y_2_d12, Y_2_d13 :  std_logic_vector(19 downto 0);
   -- timing of Y_2: (c0, 0.000000ns)
signal S_2 :  std_logic_vector(19 downto 0);
   -- timing of S_2: (c13, 1.043333ns)
signal R_2 :  std_logic_vector(18 downto 0);
   -- timing of R_2: (c13, 1.043333ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            Cin_1_d1 <=  Cin_1;
            X_1_d1 <=  X_1;
            Y_1_d1 <=  Y_1;
            Y_1_d2 <=  Y_1_d1;
            Y_1_d3 <=  Y_1_d2;
            Y_1_d4 <=  Y_1_d3;
            Y_1_d5 <=  Y_1_d4;
            Y_1_d6 <=  Y_1_d5;
            Y_1_d7 <=  Y_1_d6;
            Y_1_d8 <=  Y_1_d7;
            Y_1_d9 <=  Y_1_d8;
            Y_1_d10 <=  Y_1_d9;
            Y_1_d11 <=  Y_1_d10;
            Y_1_d12 <=  Y_1_d11;
            R_1_d1 <=  R_1;
            Cin_2_d1 <=  Cin_2;
            X_2_d1 <=  X_2;
            X_2_d2 <=  X_2_d1;
            Y_2_d1 <=  Y_2;
            Y_2_d2 <=  Y_2_d1;
            Y_2_d3 <=  Y_2_d2;
            Y_2_d4 <=  Y_2_d3;
            Y_2_d5 <=  Y_2_d4;
            Y_2_d6 <=  Y_2_d5;
            Y_2_d7 <=  Y_2_d6;
            Y_2_d8 <=  Y_2_d7;
            Y_2_d9 <=  Y_2_d8;
            Y_2_d10 <=  Y_2_d9;
            Y_2_d11 <=  Y_2_d10;
            Y_2_d12 <=  Y_2_d11;
            Y_2_d13 <=  Y_2_d12;
         end if;
      end process;
   Cin_1 <= Cin;
   X_1 <= '0' & X(46 downto 0);
   Y_1 <= '0' & Y(46 downto 0);
   S_1 <= X_1_d1 + Y_1_d12 + Cin_1_d1;
   R_1 <= S_1(46 downto 0);
   Cin_2 <= S_1(47);
   X_2 <= '0' & X(65 downto 47);
   Y_2 <= '0' & Y(65 downto 47);
   S_2 <= X_2_d2 + Y_2_d13 + Cin_2_d1;
   R_2 <= S_2(18 downto 0);
   R <= R_2 & R_1_d1 ;
end architecture;

--------------------------------------------------------------------------------
--                          FPAdd_11_52_Freq600_uid2
-- VHDL generated for DummyFPGA @ 600MHz
-- This operator is part of the Infinite Virtual Library FloPoCoLib
-- All rights reserved 
-- Authors: Florent de Dinechin, Bogdan Pasca (2010-2017)
--------------------------------------------------------------------------------
-- Pipeline depth: 14 cycles
-- Clock period (ns): 1.66667
-- Target frequency (MHz): 600
-- Input signals: X Y
-- Output signals: R
--  approx. input signal timings: X: (c0, 0.000000ns)Y: (c0, 0.000000ns)
--  approx. output signal timings: R: (c14, 0.676667ns)

library ieee;
use ieee.std_logic_1164.all;
use ieee.std_logic_arith.all;
use ieee.std_logic_unsigned.all;
library std;
use std.textio.all;
library work;

entity FPAdd_11_52_Freq600_uid2 is
    port (clk : in std_logic;
          X : in  std_logic_vector(11+52+2 downto 0);
          Y : in  std_logic_vector(11+52+2 downto 0);
          R : out  std_logic_vector(11+52+2 downto 0)   );
end entity;

architecture arch of FPAdd_11_52_Freq600_uid2 is
   component RightShifterSticky53_by_max_55_Freq600_uid4 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(52 downto 0);
             S : in  std_logic_vector(5 downto 0);
             R : out  std_logic_vector(54 downto 0);
             Sticky : out  std_logic   );
   end component;

   component IntAdder_56_Freq600_uid6 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(55 downto 0);
             Y : in  std_logic_vector(55 downto 0);
             Cin : in  std_logic;
             R : out  std_logic_vector(55 downto 0)   );
   end component;

   component Normalizer_Z_57_57_57_Freq600_uid8 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(56 downto 0);
             Count : out  std_logic_vector(5 downto 0);
             R : out  std_logic_vector(56 downto 0)   );
   end component;

   component IntAdder_66_Freq600_uid11 is
      port ( clk : in std_logic;
             X : in  std_logic_vector(65 downto 0);
             Y : in  std_logic_vector(65 downto 0);
             Cin : in  std_logic;
             R : out  std_logic_vector(65 downto 0)   );
   end component;

signal excExpFracX :  std_logic_vector(64 downto 0);
   -- timing of excExpFracX: (c0, 0.000000ns)
signal excExpFracY :  std_logic_vector(64 downto 0);
   -- timing of excExpFracY: (c0, 0.000000ns)
signal swap, swap_d1 :  std_logic;
   -- timing of swap: (c0, 1.320000ns)
signal eXmeY, eXmeY_d1 :  std_logic_vector(10 downto 0);
   -- timing of eXmeY: (c0, 1.110000ns)
signal eYmeX, eYmeX_d1 :  std_logic_vector(10 downto 0);
   -- timing of eYmeX: (c0, 1.110000ns)
signal expDiff, expDiff_d1 :  std_logic_vector(10 downto 0);
   -- timing of expDiff: (c1, 0.403333ns)
signal newX :  std_logic_vector(65 downto 0);
   -- timing of newX: (c1, 0.403333ns)
signal newY :  std_logic_vector(65 downto 0);
   -- timing of newY: (c1, 0.403333ns)
signal expX, expX_d1 :  std_logic_vector(10 downto 0);
   -- timing of expX: (c1, 0.403333ns)
signal excX :  std_logic_vector(1 downto 0);
   -- timing of excX: (c1, 0.403333ns)
signal excY :  std_logic_vector(1 downto 0);
   -- timing of excY: (c1, 0.403333ns)
signal signX :  std_logic;
   -- timing of signX: (c1, 0.403333ns)
signal signY :  std_logic;
   -- timing of signY: (c1, 0.403333ns)
signal EffSub, EffSub_d1, EffSub_d2, EffSub_d3, EffSub_d4, EffSub_d5, EffSub_d6, EffSub_d7, EffSub_d8, EffSub_d9, EffSub_d10, EffSub_d11, EffSub_d12, EffSub_d13 :  std_logic;
   -- timing of EffSub: (c1, 0.953333ns)
signal sXsYExnXY :  std_logic_vector(5 downto 0);
   -- timing of sXsYExnXY: (c1, 0.403333ns)
signal sdExnXY :  std_logic_vector(3 downto 0);
   -- timing of sdExnXY: (c1, 0.403333ns)
signal fracY :  std_logic_vector(52 downto 0);
   -- timing of fracY: (c1, 0.953333ns)
signal excRt, excRt_d1, excRt_d2, excRt_d3, excRt_d4, excRt_d5, excRt_d6, excRt_d7, excRt_d8, excRt_d9, excRt_d10, excRt_d11, excRt_d12, excRt_d13 :  std_logic_vector(1 downto 0);
   -- timing of excRt: (c1, 1.003333ns)
signal signR, signR_d1, signR_d2, signR_d3, signR_d4, signR_d5, signR_d6, signR_d7, signR_d8, signR_d9, signR_d10 :  std_logic;
   -- timing of signR: (c1, 0.953333ns)
signal shiftedOut, shiftedOut_d1 :  std_logic;
   -- timing of shiftedOut: (c1, 0.983333ns)
signal shiftVal :  std_logic_vector(5 downto 0);
   -- timing of shiftVal: (c2, 0.066667ns)
signal shiftedFracY :  std_logic_vector(54 downto 0);
   -- timing of shiftedFracY: (c3, 0.250000ns)
signal sticky, sticky_d1, sticky_d2 :  std_logic;
   -- timing of sticky: (c4, 1.143333ns)
signal fracYpad :  std_logic_vector(55 downto 0);
   -- timing of fracYpad: (c3, 0.250000ns)
signal EffSubVector, EffSubVector_d1, EffSubVector_d2 :  std_logic_vector(55 downto 0);
   -- timing of EffSubVector: (c1, 0.953333ns)
signal fracYpadXorOp :  std_logic_vector(55 downto 0);
   -- timing of fracYpadXorOp: (c3, 0.800000ns)
signal fracXpad :  std_logic_vector(55 downto 0);
   -- timing of fracXpad: (c1, 0.403333ns)
signal cInSigAdd :  std_logic;
   -- timing of cInSigAdd: (c5, 0.226667ns)
signal fracAddResult :  std_logic_vector(55 downto 0);
   -- timing of fracAddResult: (c6, 1.320000ns)
signal fracSticky :  std_logic_vector(56 downto 0);
   -- timing of fracSticky: (c6, 1.320000ns)
signal nZerosNew :  std_logic_vector(5 downto 0);
   -- timing of nZerosNew: (c11, 0.196667ns)
signal shiftedFrac :  std_logic_vector(56 downto 0);
   -- timing of shiftedFrac: (c11, 0.746667ns)
signal extendedExpInc, extendedExpInc_d1, extendedExpInc_d2, extendedExpInc_d3, extendedExpInc_d4, extendedExpInc_d5, extendedExpInc_d6, extendedExpInc_d7, extendedExpInc_d8, extendedExpInc_d9 :  std_logic_vector(11 downto 0);
   -- timing of extendedExpInc: (c2, 0.046667ns)
signal updatedExp :  std_logic_vector(12 downto 0);
   -- timing of updatedExp: (c11, 1.316667ns)
signal eqdiffsign, eqdiffsign_d1, eqdiffsign_d2, eqdiffsign_d3 :  std_logic;
   -- timing of eqdiffsign: (c11, 0.196667ns)
signal expFrac :  std_logic_vector(65 downto 0);
   -- timing of expFrac: (c11, 1.316667ns)
signal stk :  std_logic;
   -- timing of stk: (c11, 0.746667ns)
signal rnd :  std_logic;
   -- timing of rnd: (c11, 0.746667ns)
signal lsb :  std_logic;
   -- timing of lsb: (c11, 0.746667ns)
signal needToRound :  std_logic;
   -- timing of needToRound: (c11, 1.296667ns)
signal RoundedExpFrac :  std_logic_vector(65 downto 0);
   -- timing of RoundedExpFrac: (c13, 1.043333ns)
signal upExc :  std_logic_vector(1 downto 0);
   -- timing of upExc: (c13, 1.043333ns)
signal fracR, fracR_d1 :  std_logic_vector(51 downto 0);
   -- timing of fracR: (c13, 1.043333ns)
signal expR, expR_d1 :  std_logic_vector(10 downto 0);
   -- timing of expR: (c13, 1.043333ns)
signal exExpExc, exExpExc_d1 :  std_logic_vector(3 downto 0);
   -- timing of exExpExc: (c13, 1.043333ns)
signal excRt2 :  std_logic_vector(1 downto 0);
   -- timing of excRt2: (c14, 0.126667ns)
signal excR :  std_logic_vector(1 downto 0);
   -- timing of excR: (c14, 0.676667ns)
signal signR2, signR2_d1, signR2_d2, signR2_d3 :  std_logic;
   -- timing of signR2: (c11, 0.746667ns)
signal computedR :  std_logic_vector(65 downto 0);
   -- timing of computedR: (c14, 0.676667ns)
signal X_d1 :  std_logic_vector(11+52+2 downto 0);
   -- timing of X: (c0, 0.000000ns)
signal Y_d1 :  std_logic_vector(11+52+2 downto 0);
   -- timing of Y: (c0, 0.000000ns)
begin
   process(clk)
      begin
         if clk'event and clk = '1' then
            swap_d1 <=  swap;
            eXmeY_d1 <=  eXmeY;
            eYmeX_d1 <=  eYmeX;
            expDiff_d1 <=  expDiff;
            expX_d1 <=  expX;
            EffSub_d1 <=  EffSub;
            EffSub_d2 <=  EffSub_d1;
            EffSub_d3 <=  EffSub_d2;
            EffSub_d4 <=  EffSub_d3;
            EffSub_d5 <=  EffSub_d4;
            EffSub_d6 <=  EffSub_d5;
            EffSub_d7 <=  EffSub_d6;
            EffSub_d8 <=  EffSub_d7;
            EffSub_d9 <=  EffSub_d8;
            EffSub_d10 <=  EffSub_d9;
            EffSub_d11 <=  EffSub_d10;
            EffSub_d12 <=  EffSub_d11;
            EffSub_d13 <=  EffSub_d12;
            excRt_d1 <=  excRt;
            excRt_d2 <=  excRt_d1;
            excRt_d3 <=  excRt_d2;
            excRt_d4 <=  excRt_d3;
            excRt_d5 <=  excRt_d4;
            excRt_d6 <=  excRt_d5;
            excRt_d7 <=  excRt_d6;
            excRt_d8 <=  excRt_d7;
            excRt_d9 <=  excRt_d8;
            excRt_d10 <=  excRt_d9;
            excRt_d11 <=  excRt_d10;
            excRt_d12 <=  excRt_d11;
            excRt_d13 <=  excRt_d12;
            signR_d1 <=  signR;
            signR_d2 <=  signR_d1;
            signR_d3 <=  signR_d2;
            signR_d4 <=  signR_d3;
            signR_d5 <=  signR_d4;
            signR_d6 <=  signR_d5;
            signR_d7 <=  signR_d6;
            signR_d8 <=  signR_d7;
            signR_d9 <=  signR_d8;
            signR_d10 <=  signR_d9;
            shiftedOut_d1 <=  shiftedOut;
            sticky_d1 <=  sticky;
            sticky_d2 <=  sticky_d1;
            EffSubVector_d1 <=  EffSubVector;
            EffSubVector_d2 <=  EffSubVector_d1;
            extendedExpInc_d1 <=  extendedExpInc;
            extendedExpInc_d2 <=  extendedExpInc_d1;
            extendedExpInc_d3 <=  extendedExpInc_d2;
            extendedExpInc_d4 <=  extendedExpInc_d3;
            extendedExpInc_d5 <=  extendedExpInc_d4;
            extendedExpInc_d6 <=  extendedExpInc_d5;
            extendedExpInc_d7 <=  extendedExpInc_d6;
            extendedExpInc_d8 <=  extendedExpInc_d7;
            extendedExpInc_d9 <=  extendedExpInc_d8;
            eqdiffsign_d1 <=  eqdiffsign;
            eqdiffsign_d2 <=  eqdiffsign_d1;
            eqdiffsign_d3 <=  eqdiffsign_d2;
            fracR_d1 <=  fracR;
            expR_d1 <=  expR;
            exExpExc_d1 <=  exExpExc;
            signR2_d1 <=  signR2;
            signR2_d2 <=  signR2_d1;
            signR2_d3 <=  signR2_d2;
            X_d1 <=  X;
            Y_d1 <=  Y;
         end if;
      end process;
   excExpFracX <= X(65 downto 64) & X(62 downto 0);
   excExpFracY <= Y(65 downto 64) & Y(62 downto 0);
   swap <= '1' when excExpFracX < excExpFracY else '0';
   -- exponent difference
   eXmeY <= (X(62 downto 52)) - (Y(62 downto 52));
   eYmeX <= (Y(62 downto 52)) - (X(62 downto 52));
   expDiff <= eXmeY_d1 when swap_d1 = '0' else eYmeX_d1;
   -- input swap so that |X|>|Y|
   newX <= X_d1 when swap_d1 = '0' else Y_d1;
   newY <= Y_d1 when swap_d1 = '0' else X_d1;
   -- now we decompose the inputs into their sign, exponent, fraction
   expX<= newX(62 downto 52);
   excX<= newX(65 downto 64);
   excY<= newY(65 downto 64);
   signX<= newX(63);
   signY<= newY(63);
   EffSub <= signX xor signY;
   sXsYExnXY <= signX & signY & excX & excY;
   sdExnXY <= excX & excY;
   fracY <= "00000000000000000000000000000000000000000000000000000" when excY="00" else ('1' & newY(51 downto 0));
   -- Exception management logic
   with sXsYExnXY  select  
   excRt <= "00" when "000000"|"010000"|"100000"|"110000",
      "01" when "000101"|"010101"|"100101"|"110101"|"000100"|"010100"|"100100"|"110100"|"000001"|"010001"|"100001"|"110001",
      "10" when "111010"|"001010"|"001000"|"011000"|"101000"|"111000"|"000010"|"010010"|"100010"|"110010"|"001001"|"011001"|"101001"|"111001"|"000110"|"010110"|"100110"|"110110", 
      "11" when others;
   signR<= '0' when (sXsYExnXY="100000" or sXsYExnXY="010000") else signX;
   shiftedOut <= '1' when (expDiff > 54) else '0';
   shiftVal <= expDiff_d1(5 downto 0) when shiftedOut_d1='0' else CONV_STD_LOGIC_VECTOR(55,6);
   RightShifterComponent: RightShifterSticky53_by_max_55_Freq600_uid4
      port map ( clk  => clk,
                 S => shiftVal,
                 X => fracY,
                 R => shiftedFracY,
                 Sticky => sticky);
   fracYpad <= "0" & shiftedFracY;
   EffSubVector <= (55 downto 0 => EffSub);
   fracYpadXorOp <= fracYpad xor EffSubVector_d2;
   fracXpad <= "01" & (newX(51 downto 0)) & "00";
   cInSigAdd <= EffSub_d4 and not sticky_d1; -- if we subtract and the sticky was one, some of the negated sticky bits would have absorbed this carry 
   fracAdder: IntAdder_56_Freq600_uid6
      port map ( clk  => clk,
                 Cin => cInSigAdd,
                 X => fracXpad,
                 Y => fracYpadXorOp,
                 R => fracAddResult);
   fracSticky<= fracAddResult & sticky_d2; 
   LZCAndShifter: Normalizer_Z_57_57_57_Freq600_uid8
      port map ( clk  => clk,
                 X => fracSticky,
                 Count => nZerosNew,
                 R => shiftedFrac);
   extendedExpInc<= ("0" & expX_d1) + '1';
   updatedExp <= ("0" &extendedExpInc_d9) - ("0000000" & nZerosNew);
   eqdiffsign <= '1' when nZerosNew="111111" else '0';
   expFrac<= updatedExp & shiftedFrac(55 downto 3);
   stk<= shiftedFrac(2) or shiftedFrac(1) or shiftedFrac(0);
   rnd<= shiftedFrac(3);
   lsb<= shiftedFrac(4);
   needToRound<= '1' when (rnd='1' and stk='1') or (rnd='1' and stk='0' and lsb='1')
  else '0';
   roundingAdder: IntAdder_66_Freq600_uid11
      port map ( clk  => clk,
                 Cin => needToRound,
                 X => expFrac,
                 Y => "000000000000000000000000000000000000000000000000000000000000000000",
                 R => RoundedExpFrac);
   -- possible update to exception bits
   upExc <= RoundedExpFrac(65 downto 64);
   fracR <= RoundedExpFrac(52 downto 1);
   expR <= RoundedExpFrac(63 downto 53);
   exExpExc <= upExc & excRt_d12;
   with exExpExc_d1  select  
   excRt2<= "00" when "0000"|"0100"|"1000"|"1100"|"1001"|"1101",
      "01" when "0001",
      "10" when "0010"|"0110"|"1010"|"1110"|"0101",
      "11" when others;
   excR <= "00" when (eqdiffsign_d3='1' and EffSub_d13='1'  and not(excRt_d13="11")) else excRt2;
   signR2 <= '0' when (eqdiffsign='1' and EffSub_d10='1') else signR_d10;
   computedR <= excR & signR2_d3 & expR_d1 & fracR_d1;
   R <= computedR;
end architecture;
