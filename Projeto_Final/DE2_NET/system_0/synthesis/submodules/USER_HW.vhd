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

	signal REG_STATUS_RD, REG_QTD_INFRACAO_VEL_RD, REG_QTD_INFRACAO_RODIZIO_RD,REG_QTD_INFRACAO_RD: std_logic_vector (31 downto 0);

	signal dado_leitura0: std_logic_vector(31 downto 0);

	signal vel_media 	: unsigned(9 downto 0);
	signal vel_medida	: unsigned(9 downto 0);
	signal caractere_rodizio : unsigned(3 downto 0);

	begin

	caractere_rodizio <= unsigned(REG_VEL_VIA_CARACTERE_RODIZIO_WR(13 downto 10)); --Guardo o número do caractere de rodízio
	vel_media  <= unsigned(REG_VEL_VIA_CARACTERE_RODIZIO_WR(9 downto 0)); --Guardo a velocidade da via aqui
	vel_medida <= unsigned(REG_VEL_MEDIA_WR(9 downto 0)); -- Guardo a velocidade enviada pela central


    --Classificação da Multa
	REG_STATUS_RD(1 downto 0) <=
    "00" when vel_medida <= vel_media else -- Sem infração
    "01" when (vel_medida * to_unsigned(5, 3)) <= (vel_media * to_unsigned(6, 3)) else -- se está acima da velocidade, mas abaixo de 20%, senão multa grave
    "10"; 

	--Classifiação da multa de rodízio
	REG_STATUS_RD(2) <= '1' WHEN caractere_rodizio = unsigned(REG_3CARACTERES_PLACA_INF_WR(3 downto 0)) else '0';
		
		
		main_proc: process(CLK, RST)
		
		begin
			if RST = '0' then
				REG_VEL_MEDIA_WR      <= (others => '0');
				REG_VEL_VIA_CARACTERE_RODIZIO_WR     <= (others => '0');
				REG_4CARACTERES_PLACA_SUP_WR  <= (others => '0');
				REG_3CARACTERES_PLACA_INF_WR  <= (others => '0');
				REG_CARIMBO_TEMPO_WR <= (others => '0');
			elsif rising_edge(CLK) then
				
				if CS = '1' then
					if ESCREVER = '1' then
						case ADD is 
							when "000" => REG_VEL_MEDIA_WR <= DADO_ESCRITA; -- eh o endereço que quero escrever
							when "001" => REG_VEL_VIA_CARACTERE_RODIZIO_WR <= DADO_ESCRITA;
							when "010" => REG_4CARACTERES_PLACA_SUP_WR <= DADO_ESCRITA;
							when "011" => REG_3CARACTERES_PLACA_INF_WR <= DADO_ESCRITA;
							when "100" => REG_CARIMBO_TEMPO_WR <= DADO_ESCRITA;
							when others => null;
						end case;


					elsif LER = '1' then
						case ADD is
							when "010" =>
								--REG_CONTROL <= DADO_ESCRITA;
								
								if (DADO_ESCRITA(31) = '1') then
									--wr_en_bram0 <= '0';
									--REG_CONTROL(31) <= '0';
								end if;	
							when others => null;
						end case;	
					end if;
					
				end if;
	
			end if;
		end process;
		
		dado_leitura0 <= REG_STATUS_RD          			  when ADD = "000" else -- le um endereço
	               		REG_QTD_INFRACAO_VEL_RD   			  when ADD = "001" else -- le um dado que estava no endereço
	               		REG_QTD_INFRACAO_RODIZIO_RD           when ADD = "010" else -- le o registrador de controle
						REG_QTD_INFRACAO_RD                   when ADD = "011" else -- le qual eh a sequencia
						(others => '0');
		
		DADO_LEITURA <= dado_leitura0 when (CS = '1' and LER = '1') else (others => 'Z'); -- so escreve se estiver selecionado e lendo, se nao fica em Z

end architecture a_USER_HW;
