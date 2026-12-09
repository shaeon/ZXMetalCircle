	// zxmc_multi_lun: lectores de tarjetas con varias ranuras (ZXMetalCircle,
	// build.sh). Cada ranura es una unidad lógica (LUN) y Circle solo usaba la
	// 0: si la tarjeta estaba en otra ranura, no la veía ("Unit is not
	// ready" tras 10 s). Se pregunta cuántas hay (GET_MAX_LUN; sin respuesta,
	// una) y, si hay más de una, se usa la primera con tarjeta (TEST UNIT
	// READY), probándolas todas cada 100 ms hasta 10 s. Con una sola (pinchos,
	// lectores de una ranura) no cambia nada.
	m_nLUN = 0;
	{
		CUSBHostController *pLUNHost = GetHost ();
		assert (pLUNHost != 0);
		DMA_BUFFER (u8, MaxLUN, 1);
		MaxLUN[0] = 0;
		if (   pLUNHost->ControlMessage (GetEndpoint0 (),
						 REQUEST_CLASS | REQUEST_TO_INTERFACE | REQUEST_IN,
						 GET_MAX_LUN, 0, GetInterfaceNumber (), MaxLUN, 1) != 1
		    || MaxLUN[0] > 15)
		{
			MaxLUN[0] = 0;
		}

		if (MaxLUN[0] > 0)
		{
			CLogger::Get ()->Write (FromUmsd, LogDebug, "%u LUNs", MaxLUN[0] + 1U);

			boolean bFound = FALSE;
			for (unsigned nRound = 0; nRound < 100 && !bFound; nRound++)
			{
				CTimer::Get ()->MsDelay (100);

				for (unsigned nLUN = 0; nLUN <= MaxLUN[0] && !bFound; nLUN++)
				{
					m_nLUN = nLUN;

					TSCSITestUnitReady LUNTestUnitReady;
					LUNTestUnitReady.OperationCode = SCSI_OP_TEST_UNIT_READY;
					LUNTestUnitReady.Reserved      = 0;
					LUNTestUnitReady.Control       = SCSI_CONTROL;

					if (Command (&LUNTestUnitReady, sizeof LUNTestUnitReady, 0, 0, FALSE) >= 0)
					{
						bFound = TRUE;
						break;
					}

					// (lo pide la norma tras un fallo: deja la ranura lista)
					TSCSIRequestSense LUNRequestSense;
					LUNRequestSense.OperationCode    = SCSI_REQUEST_SENSE;
					LUNRequestSense.DescriptorFormat = 0;
					LUNRequestSense.Reserved1        = 0;
					LUNRequestSense.Reserved2        = 0;
					LUNRequestSense.AllocationLength = sizeof (TSCSIRequestSenseResponse7x);
					LUNRequestSense.Control          = SCSI_CONTROL;

					TSCSIRequestSenseResponse7x LUNRequestSenseResponse;
					Command (&LUNRequestSense, sizeof LUNRequestSense,
						 &LUNRequestSenseResponse, sizeof LUNRequestSenseResponse, TRUE);
				}
			}

			if (!bFound)
			{
				CLogger::Get ()->Write (FromUmsd, LogError, "No medium in any LUN");

				return FALSE;
			}

			CLogger::Get ()->Write (FromUmsd, LogNotice, "Using LUN %u", m_nLUN);
		}
	}
