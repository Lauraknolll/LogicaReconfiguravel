library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity USER_HW is 
	port(
		CLK, RST, CS : in std_logic;
		ESCREVER, LER : in std_logic;
		ADD : in std_logic_vector (2 downto 0);
		DADO_ESCRITA : in std_logic_vector (31 downto 0);
		DADO_LEITURA : out std_logic_vector (31 downto 0)
	);
end entity;

architecture a_USER_HW of USER_HW is 

	signal REG_VEL_MEDIA_WR, REG_VEL_VIA_CARACTERE_RODIZIO_WR, REG_4CARACTERES_PLACA_SUP_WR,REG_3CARACTERES_PLACA_INF_WR,REG_CARIMBO_TEMPO_WR : std_logic_vector (31 downto 0);

	signal REG_STATUS_RD : std_logic_vector (31 downto 0);
	-- NOVO: contadores agora têm valor inicial
	signal REG_QTD_INFRACAO_VEL_RD, REG_QTD_INFRACAO_RODIZIO_RD, REG_QTD_INFRACAO_RD : std_logic_vector (31 downto 0) := (others => '0');

	signal dado_leitura0: std_logic_vector(31 downto 0);

	signal vel_media 	: unsigned(9 downto 0);
	signal vel_medida	: unsigned(9 downto 0);
	signal caractere_rodizio : unsigned(3 downto 0);

	--07:00 �s 10:00
	signal pico_inf_manha : integer := 25200;
	signal pico_sup_manha : integer := 36000;
	--12:00 �s 13:00
	signal pico_inf_meio_dia : integer := 43200;
	signal pico_sup_meio_dia : integer := 46800;
	--17:00 �s 20:00
	signal pico_inf_tarde : integer := 61200;
	signal pico_sup_tarde : integer := 72000;

	begin

	caractere_rodizio <= unsigned(REG_VEL_VIA_CARACTERE_RODIZIO_WR(13 downto 10));
	vel_media  <= unsigned(REG_VEL_VIA_CARACTERE_RODIZIO_WR(9 downto 0));
	vel_medida <= unsigned(REG_VEL_MEDIA_WR(9 downto 0));

	REG_STATUS_RD(31 downto 4) <= (others => '0');
	REG_STATUS_RD(1 downto 0) <=
		"00" when vel_medida <= vel_media else
		"01" when (vel_medida * to_unsigned(5, 3)) <= (vel_media * to_unsigned(6, 3)) else
		"10"; 

	REG_STATUS_RD(2) <= '1' WHEN caractere_rodizio = unsigned(REG_3CARACTERES_PLACA_INF_WR(3 downto 0)) else '0';


	REG_STATUS_RD(3) <= '1' WHEN (unsigned(REG_CARIMBO_TEMPO_WR) >= pico_inf_manha    AND unsigned(REG_CARIMBO_TEMPO_WR) <= pico_sup_manha)    OR
	                             (unsigned(REG_CARIMBO_TEMPO_WR) >= pico_inf_meio_dia AND unsigned(REG_CARIMBO_TEMPO_WR) <= pico_sup_meio_dia) OR
	                             (unsigned(REG_CARIMBO_TEMPO_WR) >= pico_inf_tarde    AND unsigned(REG_CARIMBO_TEMPO_WR) <= pico_sup_tarde)    else '0';

		
	main_proc: process(CLK, RST)
	begin
		if RST = '1' then
			REG_VEL_MEDIA_WR                 <= (others => '0');
			REG_VEL_VIA_CARACTERE_RODIZIO_WR <= (others => '0');
			REG_4CARACTERES_PLACA_SUP_WR     <= (others => '0');
			REG_3CARACTERES_PLACA_INF_WR     <= (others => '0');
			REG_CARIMBO_TEMPO_WR             <= (others => '0');
			REG_QTD_INFRACAO_VEL_RD          <= (others => '0');
			REG_QTD_INFRACAO_RODIZIO_RD      <= (others => '0');
			REG_QTD_INFRACAO_RD              <= (others => '0');
		elsif rising_edge(CLK) then
			if CS = '1' and ESCREVER = '1' then
				case ADD is 
					when "000" => REG_VEL_MEDIA_WR <= DADO_ESCRITA;
					when "001" => 
						REG_VEL_VIA_CARACTERE_RODIZIO_WR <= DADO_ESCRITA;
						REG_QTD_INFRACAO_VEL_RD          <= (others => '0');
						REG_QTD_INFRACAO_RODIZIO_RD      <= (others => '0');
						REG_QTD_INFRACAO_RD              <= (others => '0');
					when "010" => REG_4CARACTERES_PLACA_SUP_WR <= DADO_ESCRITA;
					when "011" => REG_3CARACTERES_PLACA_INF_WR <= DADO_ESCRITA;
					when "100" =>
						REG_CARIMBO_TEMPO_WR <= DADO_ESCRITA;
						-- teve infração por velocidade
						if vel_medida > vel_media then
							REG_QTD_INFRACAO_VEL_RD <= std_logic_vector(unsigned(REG_QTD_INFRACAO_VEL_RD) + 1);
						end if;
						-- teve infração por rodízio
						if caractere_rodizio = unsigned(REG_3CARACTERES_PLACA_INF_WR(3 downto 0)) then
							REG_QTD_INFRACAO_RODIZIO_RD <= std_logic_vector(unsigned(REG_QTD_INFRACAO_RODIZIO_RD) + 1);
						end if;
						-- teve infração nesse veículo
						-- teve duas infrações
						if (vel_medida > vel_media) AND (caractere_rodizio = unsigned(REG_3CARACTERES_PLACA_INF_WR(3 downto 0))) then
							REG_QTD_INFRACAO_RD <= std_logic_vector(unsigned(REG_QTD_INFRACAO_RD) + 2);
						-- teve uma só
						elsif (vel_medida > vel_media) OR (caractere_rodizio = unsigned(REG_3CARACTERES_PLACA_INF_WR(3 downto 0))) then
							REG_QTD_INFRACAO_RD <= std_logic_vector(unsigned(REG_QTD_INFRACAO_RD) + 1);
						end if;
					when others => null;
				end case;
			end if;
		end if;
	end process;
		
	dado_leitura0 <= REG_STATUS_RD                    when ADD = "000" else
	                 REG_QTD_INFRACAO_VEL_RD          when ADD = "001" else
	                 REG_QTD_INFRACAO_RODIZIO_RD      when ADD = "010" else
	                 REG_QTD_INFRACAO_RD              when ADD = "011" else
	                 --REG_VEL_MEDIA_WR                 when ADD = "100" else
	                 --REG_VEL_VIA_CARACTERE_RODIZIO_WR when ADD = "101" else
	                 --REG_3CARACTERES_PLACA_INF_WR     when ADD = "110" else
	                 --x"DEADBEEF"                      when ADD = "111" else
	                 (others => '0');

	DADO_LEITURA <= dado_leitura0;

end architecture a_USER_HW;